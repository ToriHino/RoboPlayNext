/*
 * IMS: Iyagi Music Sound player implementation for RoboPlay
 */
 
#include <string.h>

#define READ_BUFFER       0xC000
#define READ_BUFFER_SIZE  0x1000

#include "opl.h"

#include "player_interface.h"
#include "ims.h"

/* =========================================================
 * RoboPlay player interface
 * ========================================================= */

/* =========================================================
 * Player interface: get_player_info
 *
 * Return a short string identifying this player implementation.
 * ========================================================= */
const char *get_player_info(void)
{
  return "IMS (Iyagi Music Sound) player V1.2 by RoboSoft Inc.";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
const char *get_song_title(void)
{
  return g_tune_name;
}

/* =========================================================
 * Player interface: get_song_author
 *
 * Return the author of the currently loaded song.
 * ========================================================= */
const char *get_song_author(void)
{
  return "-";
}

/* =========================================================
 * Player interface: get_song_description
 *
 * Returns the description of the currently loaded song.
 * ========================================================= */
const char *get_song_description(void)
{
  return g_bnk_filename;
}

/* =========================================================
 * Player interface: get_subsongs
 *
 * Returns the number of subsongs in the currently loaded file.
 * Note: This format does not support subsongs, so this function
 * returns a fixed value of 0.
 * ========================================================= */
uint8_t get_subsongs(void)
{
  return 0;
}

/* =========================================================
 * Player interface: get_refresh_rate
 *
 * Returns the playback refresh rate required by this player in Hz.
 * ========================================================= */
float get_refresh_rate(void)
{
  return IMS_REFRESH_HZ;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified IMS file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char *file_name)
{
  g_player_interface->use_audio_type(AUDIO_TYPE_OPL2);

  g_tune_name[0]    = '\0';
  g_num_instruments = 0;
  g_ims_num_instruments = 0;

  /* Load IMS into segments */
  g_player_interface->file_open(file_name);
  if (!load_file_data()) 
  {
    g_player_interface->file_close();
    return false;
  }
  g_player_interface->file_close();

  /* Parse header and instrument table from segments */
  if (!parse_ims()) return false;

  /* Try same-name .bnk first (e.g. YOUNG.bnk next to YOUNG.IMS).
    * If not found, fall back to standard.bnk from the framework folder. */
  build_bnk_filename(file_name);

  if (!g_player_interface->file_exists(g_bnk_filename))
  {
    memcpy(g_bnk_filename, "standard.bnk", 13);
    g_player_interface->file_open_from_framework(g_bnk_filename);
  } else 
  {
    g_player_interface->file_open(g_bnk_filename);
  }

  if (!bnk_load_info())
  {
    g_player_interface->file_close();
    return false;
  }
  resolve_instruments();
  g_player_interface->file_close();

  /* Pre-load default instrument 0 into all channels */
  for (uint8_t i = 0; i < IMS_MAX_CHANNELS; i++)
    g_channels[i].ins_index = 0;

  return true;
}

/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(const uint8_t subsong)
{
  (void)subsong;

  g_midi_cur = g_midi_start;
  g_frac = 0;
  g_delay = 0;
  g_running_status = 0;
  g_ended = false;
  g_amvib_rhythm_cache = 0;
  g_rhythm_mode = 0;

  for (uint8_t i = 0; i < IMS_MAX_CHANNELS; i++) 
  {
    g_channels[i].volume = IMS_MAX_VOLUME;
    g_channels[i].ksltl_cache = 0;
    g_channels[i].kon_oct_fnum = 0;
    g_channels[i].note_cache = 0;
    g_channels[i].key_on_cache = false;
    g_channels[i].current_pitch_bend = IMS_MID_PITCH;
    g_channels[i].ins_index = 0;
  }

  OPL_1_WRITE(OPL_REG_TEST, OPL_ENABLE_WAVE_SELECT);
  set_rhythm_mode(g_sound_mode);

  update_refresh(0x0100u);
  read_next_delay();
}

/* ========================================================
 * Player interface: update
 *
 * Advances song playback by one tick.
 * Returns true while the song is still playing, false when 
 * playback has ended.
 * ========================================================= */

bool update(void)
{
  uint32_t acc;

  if (g_ended) return false;

  acc    = (uint32_t)g_frac + g_ticks_per_update;
  g_frac = (uint16_t)acc;

  process_midi_events(acc >> 16);

  return !g_ended;
}

/* =========================================================
 * Support functions
 * ========================================================= */

/* =========================================================
 * Segment pointer
 * ========================================================= */

/* =========================================================
 * Segment selector
 *
 * Switch the current data segment if `seg_index` differs from
 * the active segment and inform the RoboPlay interface.
 * ========================================================= */
static void set_segment(uint8_t seg_index) 
{
  if (g_current_segment == seg_index) return;
  g_current_segment = seg_index;
  g_player_interface->memory_activate_segment(g_segment_list[seg_index]);
}

/* =========================================================
 * Read byte from segment
 *
 * Read one byte from the segment pointer `p`, advancing the
 * cursor and handling segment wrap.
 * ========================================================= */
static uint8_t ptr_read_u8(IMS_PTR *p)
{
  uint8_t val;
  uint8_t *addr;
  set_segment(p->seg);
  addr = (uint8_t *)SONG_BASE_ADDRESS + p->ofs;
  val  = *addr;
  p->ofs++;
  if (p->ofs >= SONG_DATA_SIZE) 
  {
    p->ofs = 0;
    p->seg++;
  }
  return val;
}

/* =========================================================
 * Read 16-bit unsigned
 *
 * Read a little-endian 16-bit unsigned value from pointer `p`.
 * ========================================================= */
static uint16_t ptr_read_u16(IMS_PTR *p)
{
  uint8_t lo, hi;
  lo = ptr_read_u8(p);
  hi = ptr_read_u8(p);
  return (uint16_t)((uint16_t)hi << 8 | lo);
}

/* =========================================================
 * Read 16-bit signed
 *
 * Read a little-endian 16-bit signed value from pointer `p`.
 * ========================================================= */
static int16_t ptr_read_i16(IMS_PTR *p)
{
  return (int16_t)ptr_read_u16(p);
}

/* =========================================================
 * Read 32-bit signed
 *
 * Read a little-endian 32-bit signed value from pointer `p`.
 * ========================================================= */
static int32_t ptr_read_i32(IMS_PTR *p)
{
  uint32_t b0, b1, b2, b3;
  b0 = ptr_read_u8(p);
  b1 = ptr_read_u8(p);
  b2 = ptr_read_u8(p);
  b3 = ptr_read_u8(p);
  return (int32_t)(b0 | ((uint32_t)b1<<8) | ((uint32_t)b2<<16) | ((uint32_t)b3<<24));
}

/* =========================================================
 * Skip bytes in segment pointer
 *
 * Advance pointer `p` by `n` bytes across segment boundaries.
 * ========================================================= */
static void ptr_skip(IMS_PTR *p, uint16_t n)
{
  uint16_t space;
  while (n > 0)
  {
    space = SONG_DATA_SIZE - p->ofs;
    if (n < space) { p->ofs += n; break; }
    n -= space;
    p->ofs = 0;
    p->seg++;
  }
}

/* =========================================================
 * Skip (32-bit) bytes in segment pointer
 *
 * Advance pointer `p` by up to 32-bit `n` bytes using safe chunks.
 * ========================================================= */
static void ptr_skip_32(IMS_PTR *p, int32_t n)
{
  while (n > 0)
  {
    uint16_t chunk = (n > 0x7FFF) ? 0x7FFF : (uint16_t)n;
    ptr_skip(p, chunk);
    n -= chunk;
  }
}

/* =========================================================
 * Refresh rate computation
 * ========================================================= */

 static void update_refresh(uint16_t multiplier_q8_8)
{
  uint32_t num;
  uint32_t result;

  num    = (uint32_t)g_basic_tempo * 65536UL / 3600UL;
  result = num * (uint32_t)g_tick_beat;
  result = (result / 256UL) * (uint32_t)multiplier_q8_8;

  g_ticks_per_update = result;
}

/* =========================================================
 * BNK file I/O helpers
 * ========================================================= */

/* =========================================================
 * BNK read helpers: u8
 *
 * Read one unsigned byte from the currently-open BNK file.
 * ========================================================= */
static uint8_t bnk_read_u8(void)
{
  uint8_t v;
  g_player_interface->file_read(&v, 1);
  return v;
}

/* =========================================================
 * BNK read helpers: u16
 *
 * Read little-endian 16-bit unsigned value from BNK file.
 * ========================================================= */
static uint16_t bnk_read_u16(void)
{
  uint8_t buf[2];
  g_player_interface->file_read(buf, 2);
  return (uint16_t)((uint16_t)buf[1] << 8 | buf[0]);
}

/* =========================================================
 * BNK read helpers: i32
 *
 * Read little-endian 32-bit signed value from BNK file.
 * ========================================================= */
static int32_t bnk_read_i32(void)
{
  uint8_t buf[4];
  g_player_interface->file_read(buf, 4);
  return (int32_t)( (uint32_t)buf[0]
                 | ((uint32_t)buf[1] << 8)
                 | ((uint32_t)buf[2] << 16)
                 | ((uint32_t)buf[3] << 24));
}

/* =========================================================
 * Case-insensitive string compare
 *
 * Compare `a` and `b` without case; returns same semantics as strcmp.
 * ========================================================= */
static int ims_stricmp(const char *a, const char *b)
{
  uint8_t ca, cb;
  while (*a && *b)
  {
    ca = (uint8_t)*a;
    cb = (uint8_t)*b;
    if (ca >= 'a' && ca <= 'z') ca = (uint8_t)(ca - 32);
    if (cb >= 'a' && cb <= 'z') cb = (uint8_t)(cb - 32);
    if (ca != cb) return (int)ca - (int)cb;
    a++; b++;
  }
  return (int)(uint8_t)*a - (int)(uint8_t)*b;
}

/* =========================================================
 * Read BNK header only
 *
 * Stores offsets for later single-pass scan.
 * ========================================================= */
static bool bnk_load_info(void)
{
  uint8_t  ver_major, ver_minor;
  char     sig[IMS_BNK_SIG_SIZE];
  uint16_t num_used;
  uint16_t i, found;
  uint16_t idx;
  uint8_t  used;
  char     name1[IMS_BNK_NAME_SIZE];
  char     name2[IMS_BNK_NAME_SIZE];

  ver_major = bnk_read_u8(); (void)ver_major;
  ver_minor = bnk_read_u8(); (void)ver_minor;
  g_player_interface->file_read(sig, IMS_BNK_SIG_SIZE); (void)sig;

  num_used         = bnk_read_u16(); (void)num_used;
  g_bnk_num_total  = bnk_read_u16();
  g_bnk_offset_names = bnk_read_i32();
  g_bnk_offset_data  = bnk_read_i32();

  /* Auto-detect case sensitivity from first two used entries */
  g_bnk_case_sensitive = false;
  g_player_interface->file_seek(g_bnk_offset_names, FILE_SEEK_START);
  found = 0;
  name1[0] = '\0';
  name2[0] = '\0';

  for (i = 0; i < g_bnk_num_total && found < 2; i++)
  {
    idx  = bnk_read_u16(); (void)idx;
    used = bnk_read_u8();
    if (found == 0)
    {
      g_player_interface->file_read(name1, IMS_BNK_NAME_SIZE);
      name1[IMS_BNK_NAME_SIZE-1] = '\0';
      if (used) found = 1;
    }
    else
    {
      g_player_interface->file_read(name2, IMS_BNK_NAME_SIZE);
      name2[IMS_BNK_NAME_SIZE-1] = '\0';
      if (used)
      {
        if (ims_stricmp(name1, name2) > 0)
          g_bnk_case_sensitive = true;
        found = 2;
      }
    }
  }

  return true;
}

/* =========================================================
 * Read one SFMOperator
 *
 * Convert 13 raw BNK bytes to packed OPL2 operator.
 * ========================================================= */
static void read_fm_operator(IMS_OPL2Op *out)
{
  uint8_t ksl, multi, feedback, attack, sustain, eg;
  uint8_t decay, release, outlevel, am, vib, ksr, fm_type;

  ksl      = bnk_read_u8();
  multi    = bnk_read_u8();
  feedback = bnk_read_u8();
  attack   = bnk_read_u8();
  sustain  = bnk_read_u8();
  eg       = bnk_read_u8();
  decay    = bnk_read_u8();
  release  = bnk_read_u8();
  outlevel = bnk_read_u8();
  am       = bnk_read_u8();
  vib      = bnk_read_u8();
  ksr      = bnk_read_u8();
  fm_type  = bnk_read_u8();

  out->ammulti = (uint8_t)((am<<7)|(vib<<6)|(eg<<5)|(ksr<<4)|multi);
  out->ksltl   = (uint8_t)((ksl<<6)|outlevel);
  out->ardr    = (uint8_t)((attack<<4)|decay);
  out->slrr    = (uint8_t)((sustain<<4)|release);
  out->fbc     = (uint8_t)((feedback<<1)|(fm_type^1));
}

/* =========================================================
 * Load BNK instrument
 *
 * Read instrument record at `record_index` into `g_instruments[slot]`.
 * ========================================================= */
static void bnk_read_instrument(uint8_t slot, uint16_t record_index)
{
  int32_t        seek_ofs;
  IMS_Instrument *ins;
  uint8_t        mode, voice_num;

  ins      = &g_instruments[slot];
  seek_ofs = g_bnk_offset_data + (int32_t)record_index * IMS_BNK_RECORD_SIZE;
  g_player_interface->file_seek(seek_ofs, FILE_SEEK_START);

  mode      = bnk_read_u8(); (void)mode;
  voice_num = bnk_read_u8(); (void)voice_num;

  read_fm_operator(&ins->mod);
  read_fm_operator(&ins->car);
  ins->mod.waveform = bnk_read_u8();
  ins->car.waveform = bnk_read_u8();
}

/* =========================================================
 * Resolve instrument names
 *
 * Single sequential pass over the BNK name table to collect
 * the needed record indices, then load only those instruments.
 * This minimises disk seeks on MSX (critical for floppy).
 * ========================================================= */
static void resolve_instruments(void)
{
  uint16_t bnk_i;
  uint16_t rec_index;
  uint8_t  used;
  char     bnk_name[IMS_BNK_NAME_SIZE];
  uint8_t  ii, jj;
  int      cmp;

  /* Temporary list of instruments we actually need to load */
  typedef struct {
    uint8_t  ims_idx;
    uint16_t rec;
  } need_t;

  need_t need[IMS_MAX_SONG_INSTRUMENTS];
  uint8_t n_need = 0;

  /* Slot 0 = silence */
  memset(&g_instruments[0], 0, sizeof(g_instruments[0]));
  g_num_instruments = 1;

  for (ii = 0; ii < g_ims_num_instruments; ii++)
    g_ims_to_slot[ii] = 0;  /* default: silence */

  /* ---------- Pass 1: sequential name table scan (no seeks) ---------- */
  g_player_interface->file_seek(g_bnk_offset_names, FILE_SEEK_START);

  for (bnk_i = 0; bnk_i < g_bnk_num_total; bnk_i++)
  {
    rec_index = bnk_read_u16();
    used      = bnk_read_u8();
    g_player_interface->file_read(bnk_name, IMS_BNK_NAME_SIZE);
    bnk_name[IMS_BNK_NAME_SIZE-1] = '\0';

    if (!used) continue;

    /* Check each still-unresolved IMS instrument name */
    for (ii = 0; ii < g_ims_num_instruments; ii++)
    {
      if (g_ims_to_slot[ii] != 0) continue;   /* already found */

      if (g_bnk_case_sensitive)
        cmp = memcmp(bnk_name, g_ims_names[ii], IMS_BNK_NAME_SIZE-1);
      else
        cmp = ims_stricmp(bnk_name, g_ims_names[ii]);

      if (cmp != 0) continue;

      /* Record that we need this instrument */
      if (n_need < IMS_MAX_SONG_INSTRUMENTS)
      {
        need[n_need].ims_idx = ii;
        need[n_need].rec     = rec_index;
        n_need++;
      }

      /* Mark this IMS entry (temporary non-zero so we don't match again) */
      g_ims_to_slot[ii] = 0xFF;

      /* Also mark any later IMS entries that have the exact same name */
      for (jj = ii + 1; jj < g_ims_num_instruments; jj++)
      {
        if (g_ims_to_slot[jj] != 0) continue;
        if (g_bnk_case_sensitive)
          cmp = memcmp(g_ims_names[jj], g_ims_names[ii], IMS_BNK_NAME_SIZE-1);
        else
          cmp = ims_stricmp(g_ims_names[jj], g_ims_names[ii]);
        if (cmp == 0)
          g_ims_to_slot[jj] = 0xFF;   /* will be fixed after loading */
      }
      break;
    }

    /* Early exit once every IMS instrument has been matched */
    if (n_need == g_ims_num_instruments) break;
  }

  /* ---------- Pass 2: load only the needed data records ---------- */
  for (ii = 0; ii < n_need; ii++)
  {
    if (g_num_instruments >= IMS_MAX_INSTRUMENTS) break;

    uint8_t slot = g_num_instruments;
    bnk_read_instrument(slot, need[ii].rec);
    g_num_instruments++;

    /* Assign the real slot to the primary IMS index and any duplicates */
    for (jj = 0; jj < g_ims_num_instruments; jj++)
    {
      if (g_ims_to_slot[jj] == 0xFF)
      {
        /* Check whether this was the one we just loaded or a duplicate */
        if (jj == need[ii].ims_idx)
        {
          g_ims_to_slot[jj] = slot;
        }
        else
        {
          /* Duplicate of the name we just resolved? */
          if (g_bnk_case_sensitive)
            cmp = memcmp(g_ims_names[jj], g_ims_names[need[ii].ims_idx], IMS_BNK_NAME_SIZE-1);
          else
            cmp = ims_stricmp(g_ims_names[jj], g_ims_names[need[ii].ims_idx]);
          if (cmp == 0)
            g_ims_to_slot[jj] = slot;
        }
      }
    }
  }

  /* Any remaining 0xFF markers (should not happen) stay as silence (0) */
  for (ii = 0; ii < g_ims_num_instruments; ii++)
    if (g_ims_to_slot[ii] == 0xFF)
      g_ims_to_slot[ii] = 0;
}

/* =========================================================
 * OPL helpers
 * ========================================================= */

/* =========================================================
 * Compute KSL/TL
 *
 * Compute the carrier total level (KSL/TL) for channel `ch`
 * scaled by the current `volume` and cached KSL settings.
 * ========================================================= */
static uint8_t get_ksltl(uint8_t ch)
{
    uint8_t  ksltl = g_channels[ch].ksltl_cache;
    uint8_t  volume = g_channels[ch].volume;
    uint16_t amplitude = OPL_TOTAL_LEVEL_MASK - (ksltl & OPL_TOTAL_LEVEL_MASK);
    uint16_t ksl_tl = (uint16_t)volume * amplitude;
    ksl_tl = ksl_tl + ksl_tl + IMS_MAX_VOLUME;
    ksl_tl = OPL_TOTAL_LEVEL_MASK - (ksl_tl / (2u * IMS_MAX_VOLUME));
    ksl_tl |= (ksltl & OPL_KSL_MASK);
    return (uint8_t)ksl_tl;
}

/* =========================================================
 * Send operator regs
 *
 * Write all OPL operator registers for the instrument `ins`
 * mapped to channel `ch`.
 * ========================================================= */
static void send_operator(uint8_t ch, const IMS_Instrument *ins)
{
  uint8_t op;

  if (ch < IMS_SNARE_CH || !g_rhythm_mode)
  {
      if (ch >= 9) return;
      op = g_op_table[ch];

      OPL_1_WRITE(OPL_REG_AM_VIB              + op, ins->mod.ammulti);
      OPL_1_WRITE(OPL_REG_KSL_LEVEL           + op, ins->mod.ksltl);
      OPL_1_WRITE(OPL_REG_ATTACK_DECAY        + op, ins->mod.ardr);
      OPL_1_WRITE(OPL_REG_SUSTAIN_RELEASE     + op, ins->mod.slrr);
      OPL_1_WRITE(OPL_REG_FEEDBACK_CONNECTION + ch, ins->mod.fbc);
      OPL_1_WRITE(OPL_REG_WAVE_SELECT         + op, ins->mod.waveform);

      g_channels[ch].ksltl_cache = ins->car.ksltl;

      OPL_1_WRITE(OPL_REG_AM_VIB          + op + IMS_CARRIER_OFFSET, ins->car.ammulti);
      OPL_1_WRITE(OPL_REG_KSL_LEVEL       + op + IMS_CARRIER_OFFSET, get_ksltl(ch));
      OPL_1_WRITE(OPL_REG_ATTACK_DECAY    + op + IMS_CARRIER_OFFSET, ins->car.ardr);
      OPL_1_WRITE(OPL_REG_SUSTAIN_RELEASE + op + IMS_CARRIER_OFFSET, ins->car.slrr);
      OPL_1_WRITE(OPL_REG_WAVE_SELECT     + op + IMS_CARRIER_OFFSET, ins->car.waveform);
  }
  else
  {
      op = g_drum_op_table[ch - IMS_SNARE_CH];
      g_channels[ch].ksltl_cache = ins->mod.ksltl;

      OPL_1_WRITE(OPL_REG_AM_VIB         + op, ins->mod.ammulti);
      OPL_1_WRITE(OPL_REG_KSL_LEVEL      + op, get_ksltl(ch));
      OPL_1_WRITE(OPL_REG_ATTACK_DECAY   + op, ins->mod.ardr);
      OPL_1_WRITE(OPL_REG_SUSTAIN_RELEASE+ op, ins->mod.slrr);
      OPL_1_WRITE(OPL_REG_WAVE_SELECT    + op, ins->mod.waveform);
  }
}

/* =========================================================
 * Set frequency
 *
 * Compute OPL f-number/block for `note` on channel `ch` and
 * update OPL frequency registers; optionally key the note on.
 * ========================================================= */
static void set_freq(uint8_t ch, int8_t note, bool key_on)
{
  int16_t tNote, signP, t2;
  uint16_t t1, tableOff;
  int16_t tblValue, block;
  uint8_t fnum_lo, kon_hi;

  if (note < 0) note = 0;
  if (note >= IMS_MAX_NOTES) note = IMS_MAX_NOTES - 1;

  /* Full AdLib pitch calculation */
  signP = (int16_t)(g_channels[ch].current_pitch_bend - IMS_MID_PITCH);
  t2 = signP >> 5;                    /* keep 8 MSB of pitch */
  t2 *= g_pitch_range;

  t1 = (uint16_t)note << 8;
  tNote = t1 + t2;

  tNote += (1 << 3);                  /* rounding */
  tNote >>= 4;                        /* 1/16 semitones */

  if (tNote < 0) tNote = 0;
  else if (tNote >= (IMS_MAX_NOTES << 4) - 1)
    tNote = (IMS_MAX_NOTES << 4) - 1;

  tableOff = g_note_mod12[tNote >> 4];
  tableOff <<= 5;
  tableOff += ((tNote << 1) & 31);

  tblValue = (int16_t)g_fnum_table[tableOff >> 1];

  block = (int16_t)g_note_div12[tNote >> 4] - 1;
  if (tblValue < 0) block++;
  if (block < 0)
  {
    block++;
    tblValue >>= 1;
  }

  g_channels[ch].note_cache = note;
  g_channels[ch].key_on_cache = key_on;

  fnum_lo = (uint8_t)(tblValue & 0xFF);
  kon_hi  = (uint8_t)((block << OPL_BLOCK_SHIFT) | ((tblValue >> 8) & OPL_FNUM_HIGH_MASK));
  g_channels[ch].kon_oct_fnum = kon_hi;

  OPL_1_WRITE(OPL_REG_FNUM_LOW + ch, fnum_lo);
  OPL_1_WRITE(OPL_REG_KEYON_BLOCK + ch, (uint8_t)(kon_hi | (key_on ? OPL_KEYON_BIT : 0)));
}

/* =========================================================
 * Pitch bend
 *
 * Update per-channel pitch-bend value and recompute frequency.
 * ========================================================= */
static void change_pitch(uint8_t ch, uint16_t pitch_bend)
{
  if (ch >= IMS_BASS_DRUM_CH && g_rhythm_mode) return;
  g_channels[ch].current_pitch_bend = pitch_bend;
  set_freq(ch, g_channels[ch].note_cache, g_channels[ch].key_on_cache);
}

/* =========================================================
 * Set volume
 *
 * Update cached volume for channel `ch` and write the
 * carrier TL register accordingly.
 * ========================================================= */
static void set_volume(uint8_t ch, uint8_t volume)
{
  uint8_t op;
  if (ch >= 9 && !g_rhythm_mode) return;
  g_channels[ch].volume = volume;
  if (ch < IMS_SNARE_CH || !g_rhythm_mode)
    op = g_op_table[ch] + IMS_CARRIER_OFFSET;
  else
    op = g_drum_op_table[ch - IMS_SNARE_CH];
  OPL_1_WRITE(OPL_REG_KSL_LEVEL + op, get_ksltl(ch));
}

/* =========================================================
 * Note on (melodic)
 *
 * Trigger melodic note on channel `ch`.
 * When force_retrigger is true we force a key-off first
 * (used by the 8n retrigger path). Normal 9n note-ons do
 * not force a key-off (matches IMPLAY behaviour).
 * ========================================================= */
static void note_on_melodic(uint8_t ch, int8_t note, bool force_retrigger)
{
  if (ch >= 9) return;

  if (force_retrigger)
  {
    OPL_1_WRITE(OPL_REG_KEYON_BLOCK + ch,
                g_channels[ch].kon_oct_fnum & (uint8_t)~OPL_KEYON_BIT);
    g_channels[ch].key_on_cache = false;
  }

  set_freq(ch, note, true);
}

/* =========================================================
 * Note off (melodic)
 *
 * Silence melodic channel `ch` (turn key off).
 * ========================================================= */
static void note_off_melodic(uint8_t ch)
{
  if (ch >= 9) return;
  OPL_1_WRITE(OPL_REG_KEYON_BLOCK + ch, g_channels[ch].kon_oct_fnum & (uint8_t)~OPL_KEYON_BIT);
  g_channels[ch].key_on_cache = false;
}

/* =========================================================
 * Note on (percussive)
 *
 * Trigger percussive instruments mapped to rhythm channels.
 * ========================================================= */
static void note_on_percussive(uint8_t ch, int8_t note)
{
  uint8_t ch_bit;
  ch_bit = (uint8_t)(1u << (4u - (uint8_t)(ch - IMS_BASS_DRUM_CH)));

  g_amvib_rhythm_cache &= (uint8_t)~ch_bit;
  OPL_1_WRITE(OPL_REG_PERCUSSION, g_amvib_rhythm_cache);
  g_channels[ch].key_on_cache = false;

  if (ch == IMS_TOMTOM_CH)
  {
    set_freq(IMS_TOMTOM_CH, note, false);
    set_freq(IMS_SNARE_CH,  (int8_t)(note + IMS_TOMTOM_TO_SNARE), false);
  } else if (ch == IMS_BASS_DRUM_CH)
  {
    set_freq(ch, note, false);
  }

  g_channels[ch].key_on_cache = true;
  g_amvib_rhythm_cache |= ch_bit;
  OPL_1_WRITE(OPL_REG_PERCUSSION, g_amvib_rhythm_cache);
}

/* =========================================================
 * Note off (percussive)
 *
 * Turn off the percussive note on rhythm channel `ch`.
 * ========================================================= */
static void note_off_percussive(uint8_t ch)
{
  uint8_t ch_bit;
  ch_bit = (uint8_t)(1u << (4u - (uint8_t)(ch - IMS_BASS_DRUM_CH)));
  g_amvib_rhythm_cache &= (uint8_t)~ch_bit;
  OPL_1_WRITE(OPL_REG_PERCUSSION, g_amvib_rhythm_cache);
  g_channels[ch].key_on_cache = false;
}

/* =========================================================
 * Rhythm mode
 *
 * Enable or disable OPL rhythm mode and initialise
 * default frequencies for drum channels when enabled.
 * ========================================================= */
static void set_rhythm_mode(uint8_t mode)
{
  if (mode)
  {
    g_amvib_rhythm_cache |= OPL_PERCUSSION_ENABLE;
    OPL_1_WRITE(OPL_REG_PERCUSSION, g_amvib_rhythm_cache);
    set_freq(IMS_TOMTOM_CH, IMS_TOMTOM_NOTE, false);
    set_freq(IMS_SNARE_CH,  IMS_SNARE_NOTE,  false);
  } else
  {
    g_amvib_rhythm_cache &= (uint8_t)~OPL_PERCUSSION_ENABLE;
    OPL_1_WRITE(OPL_REG_PERCUSSION, g_amvib_rhythm_cache);
  }
  g_rhythm_mode = mode;
}

/* =========================================================
 * File loading
 * ========================================================= */

/* =========================================================
 * Load file into segments
 *
 * Read the entire IMS file into data segments for in-memory
 * parsing and playback. Manages segment allocation.
 * ========================================================= */
static bool load_file_data(void)
{
  uint8_t  *dest;
  uint16_t  page_left;
  uint16_t  bytes_read;
  uint16_t  remaining;
  uint16_t  chunk;
  uint8_t  *src;

  dest      = SONG_BASE;
  page_left = SONG_DATA_SIZE;

  g_num_segments    = 0;
  g_current_segment = 0;
  g_segment_list[g_num_segments] = g_player_interface->memory_get_initial_segment();
  g_player_interface->memory_activate_segment(g_segment_list[g_num_segments]);
  g_num_segments++;

  do
  {
    bytes_read = g_player_interface->file_read(
                      (void *)READ_BUFFER, READ_BUFFER_SIZE);
    remaining  = bytes_read;
    src        = (uint8_t *)READ_BUFFER;

    while (remaining > 0)
    {
      chunk = (remaining < page_left) ? remaining : page_left;
      memcpy(dest, src, chunk);
      src       += chunk;
      dest      += chunk;
      remaining -= chunk;
      page_left -= chunk;

      if (page_left == 0 && remaining > 0)
      {
        if (g_num_segments >= MAX_SEGMENTS) return false;
        g_segment_list[g_num_segments] =
          g_player_interface->memory_allocate_segment();
        g_player_interface->memory_activate_segment(
          g_segment_list[g_num_segments]);
        g_num_segments++;
        dest      = SONG_BASE;
        page_left = SONG_DATA_SIZE;
      }
    }
  } while (bytes_read == READ_BUFFER_SIZE);

  g_current_segment = 0;
  g_player_interface->memory_activate_segment(g_segment_list[0]);
  return true;
}

/* =========================================================
 * Build BNK filename
 *
 * Replace the extension of `ims_filename` with ".bnk" and
 * store the result in `g_bnk_filename`.
 * ========================================================= */
static void build_bnk_filename(const char *ims_filename)
{
  const char *p;
  const char *last_dot;
  const char *last_sep;
  uint8_t     base_len;

  p         = ims_filename;
  last_dot  = NULL;
  last_sep  = NULL;

  while (*p)
  {
    if (*p == '.') last_dot  = p;
    if (*p == '/' || *p == '\\') last_sep = p;
    p++;
  }

  /* Use dot position if it's after the last separator (i.e. in filename) */
  if (last_dot && last_dot > last_sep)
  {
    base_len = (uint8_t)(last_dot - ims_filename);
  }
  else
  {
    base_len = (uint8_t)(p - ims_filename);
  }

  if (base_len > (uint8_t)(sizeof(g_bnk_filename) - 5))
    base_len = (uint8_t)(sizeof(g_bnk_filename) - 5);

  memcpy(g_bnk_filename, ims_filename, base_len);
  memcpy(g_bnk_filename + base_len, ".bnk", 5);
}

/* =========================================================
 * Parse IMS
 *
 * Parse IMS file header, MIDI data boundaries and instrument
 * table from in-memory segment data.
 * ========================================================= */
static bool parse_ims(void)
{
  IMS_PTR  p;
  uint8_t  ver_major, ver_minor;
  uint8_t  i, k;
  uint8_t  sig1, sig2;
  uint16_t num_ins;

  p.seg = 0;
  p.ofs = 0;

  ver_major = ptr_read_u8(&p); (void)ver_major;
  ver_minor = ptr_read_u8(&p); (void)ver_minor;

  ptr_read_i32(&p);   /* tuneId */

  for (i = 0; i < IMS_TUNE_NAME_SIZE; i++)
    g_tune_name[i] = (char)ptr_read_u8(&p);
  g_tune_name[IMS_TUNE_NAME_SIZE] = '\0';

  g_tick_beat = ptr_read_u8(&p);
  ptr_read_u8(&p);    /* beatMeasure -- unused */
  ptr_read_i32(&p);   /* totalTick */
  g_data_size = ptr_read_i32(&p);
  ptr_read_i32(&p);   /* nrCommand */
  ptr_skip(&p, 8);    /* filler */
  g_sound_mode  = ptr_read_u8(&p);
  g_pitch_range = ptr_read_u8(&p);
  g_basic_tempo = ptr_read_u16(&p);
  ptr_skip(&p, 8);    /* filler2 */

  /* Save MIDI data start position */
  g_midi_start = p;
  g_midi_cur   = p;

  /* Skip to end of MIDI data (may be > 64KB) */
  ptr_skip_32(&p, g_data_size);

  /* Mark the end of the MIDI stream (critical for midi_at_end) */
  g_midi_end = p;

  /* Parse IMS instrument table */
  sig1 = ptr_read_u8(&p);
  sig2 = ptr_read_u8(&p);
  if (sig1 != 0x77 || sig2 != 0x77) return false;

  num_ins = ptr_read_u16(&p);
  if (num_ins > IMS_MAX_SONG_INSTRUMENTS)
    num_ins = IMS_MAX_SONG_INSTRUMENTS;
  g_ims_num_instruments = (uint8_t)num_ins;

  for (i = 0; i < g_ims_num_instruments; i++)
  {
    for (k = 0; k < IMS_BNK_NAME_SIZE; k++)
      g_ims_names[i][k] = (char)ptr_read_u8(&p);
    g_ims_names[i][IMS_BNK_NAME_SIZE-1] = '\0';
  }

  return true;
}

/* =========================================================
 * MIDI event processing (called each tick when delay expires)
 *
 * Reads events from g_midi_cur until a non-zero delay is consumed
 * or the song ends.
 * ========================================================= */

static bool read_next_delay(void)
{
  uint8_t b;

  for (;;)
  {
    if (midi_at_end())
    {
      g_ended = true;
      return false;
    }

    b = ptr_read_u8(&g_midi_cur);

    if (b == MIDI_OVERFLOW)
    {
      g_delay += 240UL;
    }
    else
    {
      g_delay += (uint32_t)b;
      return true;
    }
  }
}

/* =========================================================
 * Dispatch MIDI event
 *
 * Handle one MIDI event whose command byte has already been read.
 * ========================================================= */
static void dispatch_event(uint8_t cmd, uint8_t ch, uint8_t p1)
{
  uint8_t  p2;
  uint16_t pitch_bend;
  uint8_t  slot;

  switch (cmd) 
  {
    case MIDI_NOTE_OFF:
        p2 = ptr_read_u8(&g_midi_cur);
        if (ch < IMS_BASS_DRUM_CH || !g_rhythm_mode)
          note_off_melodic(ch);
        else
          note_off_percussive(ch);
        if (p2 > 0)
        {
          /* Note Retrigger: replay with new velocity */
          if (ch < IMS_BASS_DRUM_CH || !g_rhythm_mode)
            note_on_melodic(ch, (int8_t)p1, true);
          else
            note_on_percussive(ch, (int8_t)p1);
          set_volume(ch, (uint8_t)(p2 & IMS_MAX_VOLUME));
        }
        break;

    case MIDI_NOTE_ON:
        p2 = ptr_read_u8(&g_midi_cur);
        if (p2 == 0)
        {
          if (ch < IMS_BASS_DRUM_CH || !g_rhythm_mode)
            note_off_melodic(ch);
          else
            note_off_percussive(ch);
        }
        else
        {
          if (ch < IMS_BASS_DRUM_CH || !g_rhythm_mode)
            note_on_melodic(ch, (int8_t)p1, false);   /* normal note-on */
          else
            note_on_percussive(ch, (int8_t)p1);
          set_volume(ch, (uint8_t)(p2 & IMS_MAX_VOLUME));
        }
        break;

    case MIDI_AFTERTOUCH:
        set_volume(ch, (uint8_t)(p1 & IMS_MAX_VOLUME));
        break;

    case MIDI_CTRL_CHANGE:
        ptr_read_u8(&g_midi_cur);   /* ignored */
        break;

    case MIDI_PROG_CHANGE:
        if (p1 < g_ims_num_instruments)
        {
          slot = g_ims_to_slot[p1];
          g_channels[ch].ins_index = slot;
          send_operator(ch, &g_instruments[slot]);
        }
        break;

    case MIDI_CHAN_PRESSURE:
        break;

    case MIDI_PITCH_BEND:
        p2 = ptr_read_u8(&g_midi_cur);
        pitch_bend = (uint16_t)p1 | ((uint16_t)p2 << 7);
        change_pitch(ch, pitch_bend);
        break;

    case MIDI_SYSEX:
        if (p1 == MIDI_ADLIB_CTRL)
        {
          uint8_t  ii, ff;
          uint16_t mult_q8_8;
          ptr_read_u8(&g_midi_cur);           /* sub-command 0x00 */
          ii        = ptr_read_u8(&g_midi_cur);
          ff        = ptr_read_u8(&g_midi_cur);
          ptr_read_u8(&g_midi_cur);           /* 0xF7 EOX */
          mult_q8_8 = (uint16_t)((uint16_t)ii << 8) | (uint16_t)(ff << 1);
          update_refresh(mult_q8_8);
        }
        else
        {
            do
            {
              p2 = ptr_read_u8(&g_midi_cur);
            } while (p2 != MIDI_EOX && !midi_at_end());
        }
        break;

    case MIDI_STOP:
        g_ended = true;
        break;

    default:
        break;
  }
}

static bool midi_at_end(void)
{
  return g_midi_cur.seg > g_midi_end.seg ||
        (g_midi_cur.seg == g_midi_end.seg &&
         g_midi_cur.ofs >= g_midi_end.ofs);
}

/* =========================================================
 * Process pending MIDI events
 *
 * Process all MIDI events scheduled at or before the current
 * tick accumulator (`g_midi_counter`) and prefetch the next delay.
 * ========================================================= */

static void process_midi_events(uint32_t elapsed)
{
  uint8_t byte, cmd, ch, p1;

  while (!g_ended)
  {
    /* Next event not due yet: consume the time and come back next update */
    if (elapsed < g_delay)
    {
      g_delay -= elapsed;
      return;
    }

    /* Event is due: spend its delay, carry the remainder to the next one */
    elapsed -= g_delay;
    g_delay  = 0;

    if (midi_at_end())
    {
      g_ended = true;
      return;
    }

    /* Read command byte (delay already consumed by read_next_delay) */
    byte = ptr_read_u8(&g_midi_cur);

    if (byte >= 0x80 && byte < 0xF0)
    {
      g_running_status = byte;
      cmd = byte & 0xF0;
      ch  = byte & 0x0F;
      p1  = ptr_read_u8(&g_midi_cur);
    }
    else if (byte < 0x80)
    {
      cmd = g_running_status & 0xF0;
      ch  = g_running_status & 0x0F;
      p1  = byte;
    }
    else if (byte == MIDI_SYSEX)
    {
      cmd = MIDI_SYSEX;
      ch  = 0;
      p1  = ptr_read_u8(&g_midi_cur);
    }
    else
    {
      cmd = byte;
      ch  = 0;
      p1  = 0;
    }

    if (cmd < 0xF0 && ch >= IMS_MAX_CHANNELS)
    {
      /* Out-of-range channel: skip the second data byte where one exists */
      if (cmd == MIDI_NOTE_OFF  || cmd == MIDI_NOTE_ON ||
          cmd == MIDI_CTRL_CHANGE || cmd == MIDI_PITCH_BEND)
        ptr_read_u8(&g_midi_cur);
    }
    else
    {
      dispatch_event(cmd, ch, p1);
    }

    if (g_ended) return;

    /* Read the delay before the next event; this adds to g_delay */
    if (!read_next_delay()) return;
  }
}
