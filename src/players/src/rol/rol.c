/*
 * RoboPlay for MSX
 * Created by RoboSoft in 2026
 *
 * rol.c
 *
 * ROL: AdLib Visual Composer music format
 */

#include <string.h>

#include "player_interface.h"
#include "rol.h"

/* Collected instrument name: read from segments before BNK file is opened */
#define MAX_COLLECTED_INSTRS  (ROL_MAX_VOICES * ROL_MAX_INSTR_EVENTS)

/* g_bnk_names and g_collected_instrs are NOT in static BSS.
 * They use READ_BUFFER (0xC000) as load-time scratch. */
#define INSTR_SCRATCH  ((CollectedInstr *)0xC000)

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
  return "ROL (AdLib Visual Composer) player V1.0 by RoboSoft";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
const char *get_song_title(void)
{
  if (g_comment[0] == '\0' ||
    memcmp(g_comment, "\\roll\\default", 13) == 0)
    return "";
  return g_comment;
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
  return "-";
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
  return (float)(g_refresh_q8_8 >> 8);
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified ROL file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char *file_name)
{
  g_player_interface->use_audio_type(AUDIO_TYPE_OPL2);

  g_comment[0]      = '\0';
  g_num_instruments = 0;
  g_num_voices      = 0;

  /* Load ROL into segments */
  g_player_interface->file_open(file_name);
  if (!load_file_data())
  {
    g_player_interface->file_close();
    return false;
  }
  g_player_interface->file_close();

  /* Parse ROL structure from segments -- no file I/O after this point
    * until we open the BNK. Sets up voice cursors and instr_ptr_saved. */
  if (!parse_rol()) return false;

  /* Collect instrument names from segment data into a flat list.
    * Must be done before opening BNK so segment reads don't interfere
    * with file I/O (both use page 2 on MSX). */
  collect_instr_names();

  /* Open BNK, load name table, resolve all instruments, close.
    * No segment reads (ptr_read_u8 etc.) happen inside this block. */
//    build_bnk_filename(file_name);
//    if (!g_player_interface->exists(g_bnk_filename)) return false;       TODO

  g_player_interface->file_open_from_framework("STANDARD.BNK");
  if (!bnk_load_info()) 
  {
    g_player_interface->file_close();
    return false;
  }
  resolve_instruments();
  g_player_interface->file_close();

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

  g_curr_tick          = 0;
  g_next_tempo_event   = 0;
  g_ended              = false;
  g_amvib_rhythm_cache = 0;
  g_rhythm_mode        = 0;

  /* Re-parse to restore all voice cursors to start of each track */
  parse_rol();
  reset_voices();

  OPL_1_WRITE(OPL2_WAVE_CTRL, OPL2_ENABLE_WAVEFORM);

  set_rhythm_mode(g_mode ^ 1);
  update_refresh(0x0100u);   /* multiplier = 1.0 in Q8.8 */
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
  uint8_t i;

  if (g_ended) return false;

  /* Tempo event */
  if (g_next_tempo_event < g_num_tempo_events && g_tempo_events[g_next_tempo_event].tick == g_curr_tick)
  {
    update_refresh(g_tempo_events[g_next_tempo_event].multiplier_q8_8);
    g_player_interface->update_refresh_rate();
    g_next_tempo_event++;
  }

  for (i = 0; i < g_num_voices; i++)
    update_voice(i);

  g_curr_tick++;

  if (g_curr_tick > g_time_of_last_note)
  {
    g_ended = true;
    return false;
  }

  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */


/* =========================================================
 * Segment-aware pointer and accessors
 * ========================================================= */

 static void activate_segment(uint8_t seg_index)
{
    if (g_current_segment == seg_index) return;
    g_current_segment = seg_index;
    g_player_interface->memory_activate_segment(g_segment_list[seg_index]);
}

/* Read one byte from ptr and advance */
static uint8_t ptr_read_u8(ROL_PTR *p)
{
    uint8_t val;
    uint8_t *addr;
    activate_segment(p->seg);
    addr = SONG_BASE + p->ofs;
    val = *addr;
    p->ofs++;
    if (p->ofs >= SONG_DATA_SIZE) 
    {
        p->ofs = 0;
        p->seg++;
    }
    return val;
}

static uint16_t ptr_read_u16(ROL_PTR *p)
{
    uint8_t lo, hi;
    lo = ptr_read_u8(p);
    hi = ptr_read_u8(p);
    return (uint16_t)((uint16_t)hi << 8 | lo);
}

static int16_t ptr_read_i16(ROL_PTR *p)
{
    return (int16_t)ptr_read_u16(p);
}

static uint32_t ptr_read_float_bits(ROL_PTR *p)
{
    uint32_t b0, b1, b2, b3;
    b0 = ptr_read_u8(p);
    b1 = ptr_read_u8(p);
    b2 = ptr_read_u8(p);
    b3 = ptr_read_u8(p);
    return b0 | ((uint32_t)b1 << 8) | ((uint32_t)b2 << 16) | ((uint32_t)b3 << 24);
}

static void ptr_skip(ROL_PTR *p, uint16_t n)
{
    uint16_t space;
    while (n > 0) {
        space = SONG_DATA_SIZE - p->ofs;
        if (n < space) {
            p->ofs += n;
            break;
        }
        n -= space;
        p->ofs = 0;
        p->seg++;
    }
}

/* Convert IEEE-754 bits to Q8.8 fixed-point.
 * value * 256 = mantissa * 2^(exponent - 142) */
static uint16_t float_bits_to_q8_8(uint32_t bits)
{
    uint8_t  exponent;
    uint8_t  shift;
    uint32_t mantissa;
    uint32_t result;

    exponent = (uint8_t)((bits >> 23) & 0xFF);
    if (exponent == 0) return 0;            /* zero / denormal */

    /* value*256 = mantissa * 2^(exponent-142); >= 142 always exceeds 0xFFFF */
    if (exponent >= 142) return 0xFFFF;

    shift = (uint8_t)(142 - exponent);      /* 1..141 */
    if (shift >= 24) return 0;

    mantissa = (bits & 0x007FFFFFUL) | 0x00800000UL;
    result = mantissa >> shift;

    if (result > 0xFFFF) return 0xFFFF;
    return (uint16_t)result;
}

/* Float bits -> uint8_t scaled by 'scale' (e.g. 127 for volume) */
static uint8_t float_bits_to_scaled_u8(uint32_t bits, uint8_t scale)
{
    uint16_t q;
    uint32_t v;
    q = float_bits_to_q8_8(bits);
    v = (uint32_t)q * scale;
    v >>= 8;
    if (v > scale) v = scale;
    return (uint8_t)v;
}

/* Float bits -> pitch bend value [0..0x3FFF]. */
static uint16_t float_bits_to_pitch(uint32_t bits)
{
    uint16_t q;
    uint32_t v;
    if (bits == 0x3F800000UL) return (uint16_t)ROL_MID_PITCH;
    q = float_bits_to_q8_8(bits);
    v = (uint32_t)q * 8191UL;
    v >>= 8;
    if (v > 0x3FFF) v = 0x3FFF;
    return (uint16_t)v;
}

/* =========================================================
 * BNK file helpers (direct file I/O, used only during load)
 * ========================================================= */

static uint8_t bnk_read_u8(void)
{
    uint8_t v;
    g_player_interface->file_read(&v, 1);
    return v;
}

static uint16_t bnk_read_u16(void)
{
    uint8_t buf[2];
    g_player_interface->file_read(buf, 2);
    return (uint16_t)((uint16_t)buf[1] << 8 | buf[0]);
}

static int32_t bnk_read_i32(void)
{
    uint8_t buf[4];
    g_player_interface->file_read(buf, 4);
    return (int32_t)(  (uint32_t)buf[0]
                     | ((uint32_t)buf[1] << 8)
                     | ((uint32_t)buf[2] << 16)
                     | ((uint32_t)buf[3] << 24));
}

/* =========================================================
 * Case-insensitive string compare
 * ========================================================= */

static int rol_stricmp(const char *a, const char *b)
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
 * BNK loading
 * ========================================================= */

/* Read BNK header only -- stores offsets for later single-pass scan. */
static bool bnk_load_info(void)
{
    uint8_t  ver_major, ver_minor;
    char     sig[BNK_SIG_SIZE];
    uint16_t num_used;

    ver_major = bnk_read_u8();
    ver_minor = bnk_read_u8();
    (void)ver_major; (void)ver_minor;

    g_player_interface->file_read(sig, BNK_SIG_SIZE);
    (void)sig;

    num_used             = bnk_read_u16(); (void)num_used;
    g_bnk_num_total      = bnk_read_u16();
    g_bnk_offset_names   = bnk_read_i32();
    g_bnk_offset_data    = bnk_read_i32();

    /* Detect case sensitivity by sampling the first two used entries.
     * Read the first BNK_INS_NAME_SIZE*2+6 bytes of the name table.
     * If the second name sorts before the first case-insensitively,
     * the BNK uses case-sensitive sorting. */
    {
        uint8_t  used1, used2;
        char     name1[BNK_INS_NAME_SIZE];
        char     name2[BNK_INS_NAME_SIZE];
        uint16_t i;
        uint8_t  found;

        g_bnk_case_sensitive = false;
        g_player_interface->file_seek(g_bnk_offset_names, FILE_SEEK_START);

        found = 0;
        name1[0] = '\0';
        name2[0] = '\0';

        for (i = 0; i < g_bnk_num_total && found < 2; i++)
        {
            bnk_read_u16();   /* index */
            used1 = bnk_read_u8();
            if (found == 0)
            {
                g_player_interface->file_read(name1, BNK_INS_NAME_SIZE);
                name1[BNK_INS_NAME_SIZE-1] = '\0';
                if (used1) found = 1;
            } 
            else
            {
                g_player_interface->file_read(name2, BNK_INS_NAME_SIZE);
                name2[BNK_INS_NAME_SIZE-1] = '\0';
                used2 = used1;
                if (used2)
                {
                    if (rol_stricmp(name1, name2) > 0)
                        g_bnk_case_sensitive = true;
                    found = 2;
                }
            }
        }
    }

    return true;
}

/* Convert one SFMOperator (13 raw bytes from BNK) to packed SOPL2Op. */
static void read_fm_operator(ROL_OPL2Op *out)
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
    out->fbc     = (uint8_t)((feedback<<1)|(fm_type^1)); /* connection bit inverted */
}

/* Read one BNK instrument record at the given record index.
 * Seeks to the correct position and reads into g_instruments[ins_slot]. */
static void bnk_read_instrument(uint8_t ins_slot, uint16_t record_index)
{
    int32_t        seek_ofs;
    ROL_Instrument *ins;
    uint8_t        mode, voice_num;

    ins      = &g_instruments[ins_slot];
    seek_ofs = g_bnk_offset_data + (int32_t)record_index * BNK_RECORD_SIZE;
    g_player_interface->file_seek(seek_ofs, FILE_SEEK_START);

    mode      = bnk_read_u8(); (void)mode;
    voice_num = bnk_read_u8(); (void)voice_num;

    read_fm_operator(&ins->mod);
    read_fm_operator(&ins->car);
    ins->mod.waveform = bnk_read_u8();
    ins->car.waveform = bnk_read_u8();
}

/* =========================================================
 * OPL2 register write helpers
 * ========================================================= */

/* Volume-scaled carrier total level. */
static uint8_t get_ksltl(uint8_t voice)
{
    uint8_t  ksltl, volume;
    uint16_t amplitude, ksl_tl;

    ksltl    = g_voices[voice].ksltl_cache;
    volume   = g_voices[voice].volume_cache;
    amplitude = (uint16_t)(OPL2_TL_MIN - (ksltl & OPL2_TL_MASK));
    ksl_tl    = (uint16_t)volume * amplitude;
    ksl_tl    = ksl_tl + ksl_tl + ROL_MAX_VOLUME;
    ksl_tl    = OPL2_TL_MIN - (ksl_tl / (2u * ROL_MAX_VOLUME));
    ksl_tl   |= (ksltl & OPL2_KSL_MASK);
    return (uint8_t)ksl_tl;
}

/* Write all OPL2 operator registers for one voice. */
static void send_operator(uint8_t voice, const ROL_Instrument *ins)
{
    uint8_t op;

    if (voice < ROL_SNARE_CH || !g_rhythm_mode)
    {
        if (voice >= ROL_MELODIC_VOICES) return;
        op = g_op_table[voice];

        OPL_1_WRITE(OPL2_AMMULTI  + op,                   ins->mod.ammulti);
        OPL_1_WRITE(OPL2_KSLTL    + op,                   ins->mod.ksltl);
        OPL_1_WRITE(OPL2_ARDR     + op,                   ins->mod.ardr);
        OPL_1_WRITE(OPL2_SLRR     + op,                   ins->mod.slrr);
        OPL_1_WRITE(OPL2_FEEDCON  + voice,                ins->mod.fbc);
        OPL_1_WRITE(OPL2_WAVEFORM + op,                   ins->mod.waveform);

        g_voices[voice].ksltl_cache = ins->car.ksltl;

        OPL_1_WRITE(OPL2_AMMULTI  + op + ROL_CARRIER_OFFSET, ins->car.ammulti);
        OPL_1_WRITE(OPL2_KSLTL    + op + ROL_CARRIER_OFFSET, get_ksltl(voice));
        OPL_1_WRITE(OPL2_ARDR     + op + ROL_CARRIER_OFFSET, ins->car.ardr);
        OPL_1_WRITE(OPL2_SLRR     + op + ROL_CARRIER_OFFSET, ins->car.slrr);
        OPL_1_WRITE(OPL2_WAVEFORM + op + ROL_CARRIER_OFFSET, ins->car.waveform);
    }
    else
    {
        op = g_drum_op_table[voice - ROL_SNARE_CH];
        g_voices[voice].ksltl_cache = ins->mod.ksltl;

        OPL_1_WRITE(OPL2_AMMULTI  + op, ins->mod.ammulti);
        OPL_1_WRITE(OPL2_KSLTL    + op, get_ksltl(voice));
        OPL_1_WRITE(OPL2_ARDR     + op, ins->mod.ardr);
        OPL_1_WRITE(OPL2_SLRR     + op, ins->mod.slrr);
        OPL_1_WRITE(OPL2_WAVEFORM + op, ins->mod.waveform);
    }
}

/* Set OPL frequency registers for a voice. */
static void set_freq(uint8_t voice, int8_t note, bool key_on)
{
    int16_t  biased;
    uint16_t freq;
    uint8_t  oct, kon_hi;

    biased = (int16_t)note + g_voices[voice].half_tone_offset;
    if (biased < 0)              biased = 0;
    if (biased >= ROL_MAX_NOTES) biased = ROL_MAX_NOTES - 1;

    freq   = g_fnum_notes[g_voices[voice].fnum_row][g_note_index[biased]];
    oct    = g_note_octave[biased];

    g_voices[voice].note_cache   = note;
    g_voices[voice].key_on_cache = key_on;

    kon_hi = (uint8_t)((oct << OPL2_BLOCK_SHIFT)
                      | ((freq >> 8) & OPL2_FNUMMSB_MASK));
    g_voices[voice].kon_oct_fnum = kon_hi;

    OPL_1_WRITE(OPL2_FREQLO    + voice, (uint8_t)(freq & OPL2_FNUMLSB_MASK));
    OPL_1_WRITE(OPL2_KEYONFNUM + voice, (uint8_t)(kon_hi | (key_on ? OPL2_KEYON_MASK : 0)));
}

/* Apply pitch bend to a voice, recomputing half_tone_offset and fnum_row. */
static void change_pitch(uint8_t voice, uint16_t pitch_bend)
{
    int32_t pbl;
    int16_t step_dir, delta, step_down;

    if (voice >= ROL_BASS_DRUM_CH && g_rhythm_mode) return;

    pbl      = (int32_t)((int16_t)(pitch_bend - ROL_MID_PITCH)) * ROL_NR_STEP_PITCH;
    step_dir = (int16_t)(pbl / (int32_t)ROL_MID_PITCH);

    if (step_dir < 0)
    {
        step_down = (int16_t)(ROL_NR_STEP_PITCH - 1 - step_dir);
        g_voices[voice].half_tone_offset = (int16_t)(-(step_down / ROL_NR_STEP_PITCH));
        delta = (int16_t)((step_down - ROL_NR_STEP_PITCH + 1) % ROL_NR_STEP_PITCH);
        if (delta) delta = (int16_t)(ROL_NR_STEP_PITCH - delta);
    }
    else
    {
        g_voices[voice].half_tone_offset = (int16_t)(step_dir / ROL_NR_STEP_PITCH);
        delta = (int16_t)(step_dir % ROL_NR_STEP_PITCH);
    }

    g_voices[voice].fnum_row = (uint8_t)delta;
    set_freq(voice, g_voices[voice].note_cache, g_voices[voice].key_on_cache);
}

/* =========================================================
 * Note on / off
 * ========================================================= */

static void note_on_melodic(uint8_t voice, int8_t note)
{
    if (voice >= ROL_MELODIC_VOICES) return;
    OPL_1_WRITE(OPL2_KEYONFNUM + voice,
              g_voices[voice].kon_oct_fnum & (uint8_t)~OPL2_KEYON_MASK);
    g_voices[voice].key_on_cache = false;
    if (note != ROL_SILENCE_NOTE)
        set_freq(voice, note, true);
}

static void note_on_percussive(uint8_t voice, int8_t note)
{
    uint8_t ch_bit;
    ch_bit = (uint8_t)(1u << (4u - (uint8_t)(voice - ROL_BASS_DRUM_CH)));

    g_amvib_rhythm_cache &= (uint8_t)~ch_bit;
    OPL_1_WRITE(OPL2_AMVIB_RHYTHM, g_amvib_rhythm_cache);
    g_voices[voice].key_on_cache = false;

    if (note != ROL_SILENCE_NOTE) {
        if (voice == ROL_TOMTOM_CH) {
            set_freq(ROL_TOMTOM_CH, note, false);
            set_freq(ROL_SNARE_CH, (int8_t)(note + ROL_TOMTOM_TO_SNARE), false);
        } else if (voice == ROL_BASS_DRUM_CH) {
            set_freq(voice, note, false);
        }
        g_voices[voice].key_on_cache = true;
        g_amvib_rhythm_cache |= ch_bit;
        OPL_1_WRITE(OPL2_AMVIB_RHYTHM, g_amvib_rhythm_cache);
    }
}

static void voice_note_on(uint8_t voice, int8_t note)
{
    if (voice < ROL_BASS_DRUM_CH || !g_rhythm_mode)
        note_on_melodic(voice, note);
    else
        note_on_percussive(voice, note);
}

/* =========================================================
 * Volume
 * ========================================================= */

static void set_volume(uint8_t voice, uint8_t volume)
{
    uint8_t op;
    if (voice >= ROL_MELODIC_VOICES && !g_rhythm_mode) return;
    g_voices[voice].volume_cache = volume;
    if (voice < ROL_SNARE_CH || !g_rhythm_mode)
        op = g_op_table[voice] + ROL_CARRIER_OFFSET;
    else
        op = g_drum_op_table[voice - ROL_SNARE_CH];
    OPL_1_WRITE(OPL2_KSLTL + op, get_ksltl(voice));
}

/* =========================================================
 * Rhythm mode
 * ========================================================= */

static void set_rhythm_mode(uint8_t mode)
{
  if (mode)
  {
    g_amvib_rhythm_cache |= OPL2_RHYTHM_MASK;
    OPL_1_WRITE(OPL2_AMVIB_RHYTHM, g_amvib_rhythm_cache);
    set_freq(ROL_TOMTOM_CH, ROL_TOMTOM_NOTE, false);
    set_freq(ROL_SNARE_CH,  ROL_SNARE_NOTE,  false);
  } else
  {
    g_amvib_rhythm_cache &= (uint8_t)~OPL2_RHYTHM_MASK;
    OPL_1_WRITE(OPL2_AMVIB_RHYTHM, g_amvib_rhythm_cache);
  }
  g_rhythm_mode = mode;
}

/* =========================================================
 * Refresh rate
 *
 * Computed in Q8.8 fixed-point throughout.
 * ========================================================= */

 static void update_refresh(uint16_t multiplier_q8_8)
{
  uint16_t tick_beat;
  uint32_t result;

  tick_beat = g_ticks_per_beat;
  if (tick_beat > ROL_MAX_TICK_BEAT) tick_beat = ROL_MAX_TICK_BEAT;

  /* (tick * basic_q8_8 * mult_q8_8) / (60 * 256)  →  freq * 256  (Q8.8) */
  result = (uint32_t)tick_beat
         * (uint32_t)g_basic_tempo_q8_8
         * (uint32_t)multiplier_q8_8;

  result >>= 8;                       /* /256 → tick * basic_q * mult */
  result = (result + 30u) / 60u;      /* /60 with rounding → freq*256 */

  if (result > 0xFFFF) result = 0xFFFF;   /* safety (optional) */
  g_refresh_q8_8 = (uint16_t)result;
}

/* =========================================================
 * ROL file loading into segments
 * ========================================================= */

static bool load_file_data(void)
{
  uint16_t bytes_read;

  g_num_segments    = 0;
  g_current_segment = 0;
  g_segment_list[g_num_segments] = g_player_interface->memory_get_initial_segment();
  g_player_interface->memory_activate_segment(g_segment_list[g_num_segments]);
  g_num_segments++;

  for (;;) {
    bytes_read = g_player_interface->file_read_to_segment(0, SONG_DATA_SIZE);

    /* A short read means end of file, so loading is finished */
    if (bytes_read < SONG_DATA_SIZE) break;

    if (g_num_segments >= MAX_SEGMENTS) return false;
    g_segment_list[g_num_segments] = g_player_interface->memory_allocate_segment();
    g_player_interface->memory_activate_segment(g_segment_list[g_num_segments]);
    g_num_segments++;
  }

  g_current_segment = 0;
  g_player_interface->memory_activate_segment(g_segment_list[0]);
  return true;
}

/* =========================================================
 * ROL file parsing
 * ========================================================= */

 static bool parse_rol(void)
{
  ROL_PTR  p;
  uint16_t ver_major, ver_minor;
  uint8_t  voice, i;
  uint16_t n;
  int16_t  time_last, total_dur;
  int16_t  dur;
  ROL_Voice *v;

  p.seg = 0;
  p.ofs = 0;

  ver_major = ptr_read_u16(&p);
  ver_minor = ptr_read_u16(&p);
  if (ver_major != ROL_VERSION_MAJOR || ver_minor != ROL_VERSION_MINOR)
      return false;

  /* Comment */
  for (i = 0; i < ROL_COMMENT_SIZE; i++)
    g_comment[i] = (char)ptr_read_u8(&p);
  g_comment[ROL_COMMENT_SIZE - 1] = '\0';

  g_ticks_per_beat = ptr_read_u16(&p);
  ptr_read_u16(&p);                       /* beats_per_measure */
  ptr_read_u16(&p);                       /* edit_scale_y */
  ptr_read_u16(&p);                       /* edit_scale_x */
  ptr_skip(&p, ROL_UNUSED1_SIZE);         /* 1 byte */
  g_mode = ptr_read_u8(&p);
  ptr_skip(&p, ROL_UNUSED2_SIZE);         /* 90 bytes */
  ptr_skip(&p, ROL_FILLER0_SIZE);         /* 38 bytes */
  ptr_skip(&p, ROL_FILLER1_SIZE);         /* 15 bytes (not on wiki) */

  g_basic_tempo_q8_8 = float_bits_to_q8_8(ptr_read_float_bits(&p));
  g_num_voices = g_mode ? ROL_MELODIC_VOICES : ROL_MAX_VOICES;

  /* --- Tempo track --- */
  n = ptr_read_u16(&p);
  if (n > ROL_MAX_TEMPO_EVENTS) n = ROL_MAX_TEMPO_EVENTS;
  g_num_tempo_events = (uint8_t)n;
  for (i = 0; i < g_num_tempo_events; i++)
  {
    g_tempo_events[i].tick            = ptr_read_i16(&p);
    g_tempo_events[i].multiplier_q8_8 = float_bits_to_q8_8(ptr_read_float_bits(&p));
  }

  g_time_of_last_note = 0;

  /* --- Voice tracks --- */
  for (voice = 0; voice < g_num_voices; voice++)
  {
    v = &g_voices[voice];

    /* ---- Note track ---- */
    ptr_skip(&p, ROL_FILLER_SIZE);      /* 15-byte track name */
    time_last = ptr_read_i16(&p);
    total_dur = 0;
    v->notes_left = 0;

    if (time_last != 0)
    {
      /* Save cursor at first note event */
      v->note_ptr = p;

      /* Walk through to count events and advance p past them */
      do
      {
        ptr_read_i16(&p);           /* note number */
        dur = ptr_read_i16(&p);
        total_dur += dur;
        v->notes_left++;
      } while (total_dur < time_last);

      if (time_last > g_time_of_last_note)
        g_time_of_last_note = time_last;
    }
    ptr_skip(&p, ROL_FILLER_SIZE);      /* 15-byte trailing skip */

    /* ---- Instrument track ---- */
    n = ptr_read_u16(&p);
    v->instrs_left = (uint8_t)(n < ROL_MAX_INSTR_EVENTS ? n : ROL_MAX_INSTR_EVENTS);

    /* Save cursor at start of first event for resolve_instruments().
      * Then skip past all n events so p advances to the next track. */
    g_voices[voice].instr_ptr_saved = p;
    ptr_skip(&p, (uint16_t)n * (2u + BNK_INS_NAME_SIZE + ROL_INSTR_FILLER_SIZE));
    ptr_skip(&p, ROL_FILLER_SIZE);      /* 15-byte trailing skip */

    /* ---- Volume track ---- */
    n = ptr_read_u16(&p);
    v->volumes_left = (uint8_t)(n < 255 ? n : 255);

    if (n > 0)
    {
      v->volume_ptr = p;
      {
        ROL_PTR tmp;
        tmp = v->volume_ptr;
        v->next_volume_tick = ptr_read_i16(&tmp);
      }
      ptr_skip(&p, (uint16_t)v->volumes_left * 6u);
    }
    else
    {
      v->next_volume_tick = 0x7FFF;
    }
    ptr_skip(&p, ROL_FILLER_SIZE);      /* 15-byte trailing skip */

    /* ---- Pitch track ---- */
    n = ptr_read_u16(&p);
    v->pitches_left = (uint8_t)(n < 255 ? n : 255);

    if (n > 0)
    {
      v->pitch_ptr = p;
      {
        ROL_PTR tmp;
        tmp = v->pitch_ptr;
        v->next_pitch_tick = ptr_read_i16(&tmp);
      }
      ptr_skip(&p, (uint16_t)v->pitches_left * 6u);
    } 
    else 
    {
      v->next_pitch_tick = 0x7FFF;
    }
    /* No trailing skip for pitch track */
  }

  return true;
}

/* =========================================================
 * Instrument name collection and resolution.
 * ========================================================= */

/* Phase 1: collect tick+name pairs from segments into READ_BUFFER. */
static void collect_instr_names(void)
{
    CollectedInstr *scratch;
    uint8_t         voice, i, k;
    uint8_t         total;
    uint8_t         count;
    ROL_PTR         p;

    scratch = INSTR_SCRATCH;
    total   = 0;

    for (voice = 0; voice < g_num_voices; voice++) {
        count = g_voices[voice].instrs_left;
        if (count > ROL_MAX_INSTR_EVENTS) count = ROL_MAX_INSTR_EVENTS;

        g_collected_base[voice]    = total;
        g_instr_event_count[voice] = count;

        if (count == 0) continue;

        p = g_voices[voice].instr_ptr_saved;

        for (i = 0; i < count && total < MAX_COLLECTED_INSTRS; i++, total++) {
            scratch[total].tick = ptr_read_i16(&p);
            for (k = 0; k < BNK_INS_NAME_SIZE; k++)
                scratch[total].name[k] = (char)ptr_read_u8(&p);
            scratch[total].name[BNK_INS_NAME_SIZE - 1] = '\0';
            ptr_skip(&p, ROL_INSTR_FILLER_SIZE);
        }
    }
}

/* Phase 2: single sequential scan of BNK name table.
 * For each BNK entry that matches a collected name, load the instrument
 * data once and assign its slot index to all matching events. */
static void resolve_instruments(void)
{
    CollectedInstr *scratch;
    uint8_t  total_collected;
    uint16_t bnk_i;
    uint16_t rec_index;
    uint8_t  used;
    char     bnk_name[BNK_INS_NAME_SIZE];
    uint8_t  voice, i, ci, ei;
    int      cmp;
    uint8_t  ins_slot;
    int32_t  name_pos;

    scratch = INSTR_SCRATCH;

    /* Count total collected entries */
    total_collected = 0;
    for (voice = 0; voice < g_num_voices; voice++)
        total_collected = (uint8_t)(total_collected + g_instr_event_count[voice]);

    /* Slot 0 = silence (zero-initialised instrument, written by memset) */
    memset(g_instruments, 0, sizeof(g_instruments[0]));
    g_num_instruments = 1;

    /* Copy ticks, default ins_index to 0 (silence) */
    for (voice = 0; voice < g_num_voices; voice++) {
        for (i = 0; i < g_instr_event_count[voice]; i++) {
            ci = g_collected_base[voice] + i;
            g_instr_events[voice][i].tick      = scratch[ci].tick;
            g_instr_events[voice][i].ins_index = 0;
        }
    }

    /* Single sequential scan of BNK name table */
    g_player_interface->file_seek(g_bnk_offset_names, FILE_SEEK_START);

    for (bnk_i = 0; bnk_i < g_bnk_num_total; bnk_i++) {
        rec_index = bnk_read_u16();
        used      = bnk_read_u8();
        g_player_interface->file_read(bnk_name, BNK_INS_NAME_SIZE);
        bnk_name[BNK_INS_NAME_SIZE - 1] = '\0';

        if (!used) continue;

        /* Check if any collected entry matches this BNK name.
         * We break after the first match, so the instrument load
         * inside the loop body is reached at most once per BNK entry. */
        ins_slot = 0;

        for (ci = 0; ci < total_collected; ci++) {
            if (g_bnk_case_sensitive)
                cmp = memcmp(bnk_name, scratch[ci].name, BNK_INS_NAME_SIZE - 1);
            else
                cmp = rol_stricmp(bnk_name, scratch[ci].name);

            if (cmp != 0) continue;

            /* Load instrument data -- seek into data section and back.
             * Must save/restore position to preserve the name table scan.
             * Next entry starts at offset_names + (bnk_i+1)*12. */
            if (g_num_instruments < ROL_MAX_INSTRUMENTS) {
                name_pos = g_bnk_offset_names + (int32_t)(bnk_i + 1) * 12;

                ins_slot = g_num_instruments;
                bnk_read_instrument(ins_slot, rec_index);
                g_num_instruments++;

                g_player_interface->file_seek(name_pos, FILE_SEEK_START);
            }

            /* Assign slot to all events whose name matches this BNK entry */
            for (voice = 0; voice < g_num_voices; voice++) {
                for (i = 0; i < g_instr_event_count[voice]; i++) {
                    ei = g_collected_base[voice] + i;
                    if (g_bnk_case_sensitive)
                        cmp = memcmp(scratch[ei].name, bnk_name,
                                     BNK_INS_NAME_SIZE - 1);
                    else
                        cmp = rol_stricmp(scratch[ei].name, bnk_name);
                    if (cmp == 0)
                        g_instr_events[voice][i].ins_index = ins_slot;
                }
            }
            break;
        }
    }
}

/* =========================================================
 * Per-voice tick update
 * Event data is read live from segment memory via cursors.
 * ========================================================= */

static void update_voice(uint8_t voice)
{
    ROL_Voice    *v;
    uint8_t       idx;
    int8_t        note;
    uint32_t      fbits;
    uint8_t       volume;
    uint16_t      pitch;
    uint8_t       ei;
    ROL_PTR       tmp;

    v = &g_voices[voice];
    if (v->notes_left == 0 || v->note_end) return;

    /* --- Instrument event --- */
    if (!v->instr_end) {
        if (v->instrs_left > 0) {
            ei = g_instr_event_count[voice] - v->instrs_left;
            if (g_instr_events[voice][ei].tick == g_curr_tick) {
                idx = g_instr_events[voice][ei].ins_index;
                send_operator(voice, &g_instruments[idx]);
                v->instrs_left--;
            }
        } else {
            v->instr_end = true;
        }
    }

    /* --- Volume event --- */
    if (!v->volume_end) {
        if (v->volumes_left > 0 && v->next_volume_tick == g_curr_tick) {
            ptr_read_i16(&v->volume_ptr);   /* consume tick field */
            fbits  = ptr_read_float_bits(&v->volume_ptr);
            volume = float_bits_to_scaled_u8(fbits, ROL_MAX_VOLUME);
            set_volume(voice, volume);
            v->volumes_left--;
            if (v->volumes_left > 0) {
                tmp = v->volume_ptr;
                v->next_volume_tick = ptr_read_i16(&tmp);
            } else {
                v->volume_end = true;
            }
        }
    }

    /* --- Note advance --- */
    if (v->force_note || (v->note_elapsed >= v->note_duration)) {
        /* On force_note (first tick): play note 0 without considering "previous note done".
         * On subsequent advances: the previous note is done; if no notes remain, key off. */
        if (!v->force_note) {
            if (v->notes_left == 0) {
                voice_note_on(voice, ROL_SILENCE_NOTE);
                v->note_end = true;
                return;
            }
        }

        /* Read next note from segment cursor */
        note             = (int8_t)(ptr_read_i16(&v->note_ptr) + ROL_SILENCE_NOTE);
        v->note_duration = ptr_read_i16(&v->note_ptr);
        v->notes_left--;
        voice_note_on(voice, note);
        v->note_elapsed = 0;
        v->force_note   = false;
    }

    /* --- Pitch event --- */
    if (!v->pitch_end) {
        if (v->pitches_left > 0 && v->next_pitch_tick == g_curr_tick) {
            ptr_read_i16(&v->pitch_ptr);    /* consume tick field */
            fbits = ptr_read_float_bits(&v->pitch_ptr);
            pitch = float_bits_to_pitch(fbits);
            change_pitch(voice, pitch);
            v->pitches_left--;
            if (v->pitches_left > 0) {
                tmp = v->pitch_ptr;
                v->next_pitch_tick = ptr_read_i16(&tmp);
            } else {
                v->pitch_end = true;
            }
        }
    }

    v->note_elapsed++;
}

/* =========================================================
 * Voice reset
 * ========================================================= */

static void reset_voices(void)
{
    uint8_t    i;
    ROL_Voice *v;

    for (i = 0; i < g_num_voices; i++) {
        v = &g_voices[i];
        /* note_ptr, volume_ptr, pitch_ptr, instr_ptr_saved are restored
         * by parse_rol() which is called before reset_voices() on rewind. */
        v->instrs_left      = g_instr_event_count[i];
        v->note_duration    = 0;
        v->note_elapsed     = 0;
        v->force_note       = true;
        v->note_end         = false;
        v->instr_end        = (g_instr_event_count[i] == 0);
        v->volume_end       = false;
        v->pitch_end        = false;
        v->ksltl_cache      = 0;
        v->volume_cache     = ROL_MAX_VOLUME;
        v->kon_oct_fnum     = 0;
        v->note_cache       = 0;
        v->key_on_cache     = false;
        v->half_tone_offset = 0;
        v->fnum_row         = 0;
    }
}

