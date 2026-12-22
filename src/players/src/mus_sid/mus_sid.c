/*
 * MUS: COMPUTE!'s Enhanced SID Player music format player implementation for RoboPlay
 */

#include <string.h>

#include "player_interface.h"
#include "mus_sid.h"

static void mus_sid_write_register(const uint8_t reg, const uint8_t value)
{
  if (value != 0xFF && g_c->sid_reg_cache[reg] == value) return;

  g_c->sid_reg_cache[reg] = value;
  g_player_interface->write_sid_register((uint8_t) (reg + g_c->sid_reg_offset), value);
}

/* =========================================================
 * RoboPlay player interface
 * ========================================================= */

/* =========================================================
 * Player interface: get_player_info
 *
 * Return a short string identifying this player implementation.
 * ========================================================= */
char *get_player_info(void)
{
  return "COMPUTE!'s Enhanced Sidplayer player V1.1 by RoboSoft Inc.";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
char *get_song_title(void)
{
  return g_title[0] ? g_title : "-";
}

/* =========================================================
 * Player interface: get_song_author
 *
 * Return the author of the currently loaded song.
 * ========================================================= */
char *get_song_author(void)
{
  return "-";
}

/* =========================================================
 * Player interface: get_song_description
 *
 * Get additional description of currently loaded song
 * ========================================================= */
char *get_song_description(void)
{
  return g_description[0] ? g_description : "-";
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
  /* fixed 60 Hz tick */
  return 60.0f;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified MUS file and sample kit files.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char *file_name)
{
  g_c                     = &g_ctx[0];
  g_ctx[0].sid_reg_offset = 0;
  g_has_str               = false;

  g_player_interface->use_audio_type(AUDIO_TYPE_SID);

  g_player_interface->file_open(file_name);
  if (!load_file_data())
  {
    g_player_interface->file_close();
    return false;
  }
  g_player_interface->file_close();

  /* Optional .STR: the song for SID voices 4-6 (second SID chip) */
  load_str(file_name);

  /* Optional .WDS: lyrics */
  load_wds(file_name);

  mus_sid_init_all();
  return true;
}

/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(const uint8_t subsong)
{
  (void) subsong;
  mus_sid_hush();
  mus_sid_init_all();

  /* Lyric line 0 is the song title and is never shown; FLG number k
   * shows line k (blank lines included -- they clear the display). */
  g_lyric_current = (g_lyric_line_count > 1) ? 1 : 0;
}

/* =========================================================
 * Player interface: update
 *
 * Advances song playback by one tick.
 * Returns true while the song is still playing, false when
 * playback has ended.
 * ========================================================= */
bool update(void)
{
  bool playing;

  g_c = &g_ctx[0];
  mus_sid_tick();
  playing = (g_sid_status & SIDSTAT_ALL_VOICES_MASK) != 0;

  if (g_has_str)
  {
    g_c = &g_ctx[1];
    mus_sid_tick();
    if ((g_sid_status & SIDSTAT_ALL_VOICES_MASK) != 0) playing = true;
    g_c = &g_ctx[0];
  }

  /* the song is over when BOTH chips have no voices left */
  if (!playing)
  {
    mus_sid_hush();
    return false;
  }
  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */

/* The page at SONG_BASE is shared by both songs, so what is cached is the
 * HOST segment that is mapped (g_mapped_segment), not a per-song index. */
static void set_segment(uint8_t seg_index)
{
  uint8_t host = g_segment_list[seg_index];
  if (g_mapped_segment == host) return;
  g_mapped_segment = host;
  g_player_interface->memory_activate_segment(host);
}

/* Read one byte from ptr and advance, rolling into the next segment
 * automatically at the 16KB boundary. */
static uint8_t ptr_read_u8(MUS_SID_PTR *p)
{
  uint8_t  val;
  uint8_t *addr;
  if (p->seg >= g_num_segments) return 0; /* ran off the end of the file */
  set_segment(p->seg);
  addr = SONG_BASE + p->ofs;
  val  = *addr;
  p->ofs++;
  if (p->ofs >= SONG_DATA_SIZE)
  {
    p->ofs = 0;
    p->seg++;
  }
  return val;
}

static uint16_t ptr_read_u16(MUS_SID_PTR *p)
{
  uint16_t lo, hi;
  lo = ptr_read_u8(p);
  hi = ptr_read_u8(p);
  return (uint16_t) (lo | (hi << 8));
}

static void ptr_skip(MUS_SID_PTR *p, uint16_t n)
{
  uint16_t space;
  while (n > 0)
  {
    space = SONG_DATA_SIZE - p->ofs;
    if (n < space)
    {
      p->ofs += n;
      break;
    }
    n -= space;
    p->ofs = 0;
    p->seg++;
  }
}

/* =========================================================
 * HUSH_PLAYER
 * Silence all voices, disable the filter. No timer to reset -- the
 * framework's fixed 60 Hz tick replaces it.
 * ========================================================= */

static void mus_sid_hush(void)
{
  uint8_t chip, v;

  for (chip = 0; chip < (g_has_str ? MUS_SID_NUM_CHIPS : 1); chip++)
  {
    g_c = &g_ctx[chip];
    for (v = 0; v < MUS_SID_NUM_VOICES; v++)
    {
      SID_WRITE(SID_VOICE_BASE(v) + SID_REG_CONTROL, 0x00);
      SID_WRITE(SID_VOICE_BASE(v) + SID_REG_FREQ_HI, 0x00);
    }
    /* Filters off on all voices; bit 3 enables external-audio passthrough,
     * matching the original's HUSH_PLAYER behavior exactly. */
    SID_WRITE(SID_REG_FILTER_RES_ROUTE, 0x08);
  }
  g_c = &g_ctx[0];
}

/* INIT_SONG for every loaded song (chip 1 = .MUS, chip 2 = .STR) and start
 * all voices: "Set SID_STATUS to %00000111 to start playing all voices" --
 * INIT_SONG itself deliberately leaves voices off. */
static void mus_sid_init_all(void)
{
  uint8_t chip;

  for (chip = 0; chip < (g_has_str ? MUS_SID_NUM_CHIPS : 1); chip++)
  {
    g_c = &g_ctx[chip];
    mus_sid_init_song();
    g_sid_status = SIDSTAT_ALL_VOICES_MASK;
  }
  g_c = &g_ctx[0];
}

/* =========================================================
 * INIT_SONG
 * Clear working memory, set defaults, program the SID with its initial
 * per-voice values, and locate each voice's data stream from the three
 * size words in the .mus header.
 *
 * Assumes g_segment_list[0..g_num_segments-1] already holds the song's
 * data (populated by load_file_data()), with byte 0 of the file at
 * segment index 0, offset 0.
 *
 * .mus layout (see musFileFormat.md):
 *   [0-1]  load address (ignored)
 *   [2-3]  voice 1 size (lo,hi)
 *   [4-5]  voice 2 size (lo,hi)
 *   [6-7]  voice 3 size (lo,hi)
 *   [8...] voice 1 data, then voice 2 data, then voice 3 data,
 *          then a NUL-terminated song description.
 * ========================================================= */

static void mus_sid_init_song(void)
{
  MUS_SID_PTR cursor;
  uint16_t    voice_size[MUS_SID_NUM_VOICES];
  uint8_t     v;

  memset(g_c->sid_reg_cache, 0xFF, sizeof(g_c->sid_reg_cache));
  memset(g_voices, 0, sizeof(g_voices));
  memset(g_call_stack_return_ptr, 0, sizeof(g_call_stack_return_ptr));
  memset(g_call_stack_state, 0, sizeof(g_call_stack_state));

  g_sid_status         = 0;
  g_flag_status        = 0;
  g_filter_sweep_state = 0;
  g_filter_cutoff      = 0;
  g_lfo = g_lfo_a = g_lfo_b = g_lfo_c = 0;
  g_lfo_ramp_up = g_lfo_ramp_down = 0;
  g_global_dst_a = g_global_dst_b = 0;
  g_oscillator_voice3 = g_env_gen_output_voice3 = 0;
  memset(g_phrase_def_ptr, 0, sizeof(g_phrase_def_ptr));
  g_mapped_segment = MUS_SID_SEG_NONE; /* force the first real page-in below */

  /* Filter/volume defaults */
  g_filter_control = 0x08; /* filters off, ext audio in */
  g_vol_and_filter = 0x08; /* volume 8 of 15, no filter modes */
  SID_WRITE(SID_REG_FILTER_CUTOFF_LO, 0x00);
  SID_WRITE(SID_REG_FILTER_CUTOFF_HI, 0x00);
  SID_WRITE(SID_REG_FILTER_RES_ROUTE, g_filter_control);
  SID_WRITE(SID_REG_MODE_VOLUME, g_vol_and_filter);

  g_tempo             = 0x90;
  g_tempo_table_value = 0x60;
  g_utl_value         = 0x0C;
  g_max_modulation    = 0xFF;
  /* g_cia_timer_a intentionally left at 0: unused until JIF is ported */

  cursor.seg    = 0;
  cursor.ofs    = 2; /* skip the 2-byte load address */
  voice_size[0] = ptr_read_u16(&cursor);
  voice_size[1] = ptr_read_u16(&cursor);
  voice_size[2] = ptr_read_u16(&cursor);
  /* cursor is now at offset 8: the start of voice 1's data */

  for (v = 0; v < MUS_SID_NUM_VOICES; v++)
  {
    MUS_SID_VOICE *vc = &g_voices[v];

    vc->cmd_ptr               = cursor;
    vc->hed_return_ptr        = cursor;
    vc->measure               = 0xFF00; /* hi=$FF lo=$00, matches original */
    vc->note_jiffies_left     = 1;
    vc->utv_value             = 1;
    vc->voice_for_call_phrase = v;
    vc->voice_for_hed_def     = v;
    vc->release_point         = 4;
    vc->phrase_call_sp        = g_min_call_stack[v];
    vc->tps_c                 = 0x5B;
    vc->pulse_width           = (int16_t) 0x0800;
    vc->pulse_width_applied   = (int16_t) 0x0800; /* lo=0, hi=$08 */
    vc->vc_control            = 0x40;             /* pulse waveform, gate off */
    vc->attack_decay          = 0x20;
    vc->sus_release           = 0xF5;

    /* Program the voice's 7 SID registers directly, exactly as the
     * original's setInitVoiceValuesLoop does via ($63),y writes. */
    SID_WRITE(SID_VOICE_BASE(v) + SID_REG_FREQ_LO, 0x00);
    SID_WRITE(SID_VOICE_BASE(v) + SID_REG_FREQ_HI, 0x00);
    SID_WRITE(SID_VOICE_BASE(v) + SID_REG_PW_LO, 0x00);
    SID_WRITE(SID_VOICE_BASE(v) + SID_REG_PW_HI, 0x08);
    SID_WRITE(SID_VOICE_BASE(v) + SID_REG_CONTROL, vc->vc_control);
    SID_WRITE(SID_VOICE_BASE(v) + SID_REG_ATTACK_DECAY, vc->attack_decay);
    SID_WRITE(SID_VOICE_BASE(v) + SID_REG_SUSTAIN_RELEASE, vc->sus_release);

    ptr_skip(&cursor, voice_size[v]);
  }

  /* Only the main .MUS has credits (a .STR carries just a NUL) */
  if (g_c != &g_ctx[0]) return;

  /* cursor now points at the song description (multi-line, $0D separated,
   * ends with 0).  Typical layout:
   *
   *   "SONG TITLE"          <- line 0 (may be quoted, centred with spaces)
   *   <banner art / color>  <- PETSCII graphics, dropped
   *   SID BY SOMEONE        <- credits
   *
   * Line 0 (first line with text) becomes the title; every other text
   * field becomes the description, joined with " / ".  A graphics glyph, or
   * a run of 3+ spaces, separates fields inside a line.  The credits are
   * shown by the original in the upper-case/graphics charset, so $C1-$DA
   * are GRAPHICS here (banner art), not lowercase letters as in .WDS. */
  {
    uint8_t  tlen = 0, dlen = 0, blank = 0;
    bool     in_title = true, sep = false;
    uint16_t n;

    g_title[0]       = '\0';
    g_description[0] = '\0';

    for (n = 0; n < 512; n++)
    {
      uint8_t c = ptr_read_u8(&cursor);
      char    ch;

      if (c == 0) break; /* end of description */

      if (c == 0x0D || c == 0x8D) /* end of line */
      {
        if (in_title)
        {
          if (tlen) in_title = false;
        } /* empty (art) lines don't count */
        else
          sep = true;
        blank = 0;
        continue;
      }
      if (c == 0x14) /* DEL */
      {
        if (in_title)
        {
          if (tlen) tlen--;
        }
        else if (dlen)
          dlen--;
        continue;
      }

      ch = (c >= 0xC1 && c <= 0xDA) ? 0 : petscii_to_msx(c);

      if (ch == ' ')
      {
        if (blank < 250) blank++;
        continue;
      }
      if (ch == 0)
      {
        if (petscii_is_glyph(c) && blank < 250) blank += 3; /* glyph = gap */
        continue;                                           /* color codes: zero width */
      }
      if (ch == '"' && in_title) continue; /* strip title quotes */

      /* a gap of 3+ starts a new field */
      if (in_title && tlen && blank >= 3)
      {
        in_title = false;
        sep      = true;
      }
      if (!in_title && blank >= 3) sep = true;

      if (in_title)
      {
        if (tlen && blank && tlen < MUS_SID_DESC_MAX - 1) g_title[tlen++] = ' ';
        if (tlen < MUS_SID_DESC_MAX - 1) g_title[tlen++] = ch;
      }
      else
      {
        if (dlen)
        {
          if (sep)
          {
            if (dlen + 3 < MUS_SID_DESC_MAX - 1)
            {
              g_description[dlen++] = ' ';
              g_description[dlen++] = '/';
              g_description[dlen++] = ' ';
            }
          }
          else if (blank && dlen < MUS_SID_DESC_MAX - 1)
            g_description[dlen++] = ' ';
        }
        if (dlen < MUS_SID_DESC_MAX - 1) g_description[dlen++] = ch;
        sep = false;
      }
      blank = 0;
    }
    while (tlen > 0 && g_title[tlen - 1] == ' ')
      tlen--;
    while (dlen > 0 && g_description[dlen - 1] == ' ')
      dlen--;
    g_title[tlen]       = '\0';
    g_description[dlen] = '\0';
  }
}

/* =========================================================
 * Tick / ProcessVoice / DecodeCommand / RouteCommand
 *
 * Ported from the IRQ handler, ProcessVoice, DecodeCommand and
 * RouteCommand in sidobj64.asm. Traced instruction-by-instruction
 * (not re-derived from the prose comments, several of which turned
 * out to be imprecise -- see the notes throughout).
 *
 * KNOWN GAPS (flagged rather than guessed at):
 *   - OtherError's exact SID_STATUS value (used in the note-duration
 *     dotted-note arithmetic) is a best guess (0x18); not confirmed
 *     against the source.
 *   - The dotted/double-dotted note-length arithmetic in
 *     calculate_note_duration()'s startNoteLenCalc path is ported
 *     instruction-by-instruction rather than as a derived formula,
 *     specifically because it's the densest, least-certain part of
 *     the whole file -- worth checking against real playback first.
 * LFO stepping (lfo_step) and SRC/DST/SCA per-tick modulation blending
 * (dst_distribute) are now ported and traced instruction-by-instruction
 * -- see musFileFormat cross-checks in each function's comment.
 * ========================================================= */

static void illegal_duration_error(void)
{
  g_sid_status = 0x10;
}
static void other_error(void)
{
  g_sid_status = 0x18;
} /* best guess, unconfirmed */

/* Mirrors "asl / rol / rol": a 3-bit rotate-left where the bit that
 * would be bit5 of the input is lost (replaced by 0), because ASL's
 * first shift discards it rather than rotating it -- NOT a clean
 * arithmetic formula, done step-by-step to avoid mis-deriving it. */
static uint8_t asl_rol_rol(uint8_t v)
{
  uint8_t c1 = (uint8_t) (v >> 7);
  v          = (uint8_t) (v << 1);
  {
    uint8_t c2 = (uint8_t) (v >> 7);
    v          = (uint8_t) ((v << 1) | c1);
    c1         = c2;
  }
  v = (uint8_t) ((v << 1) | c1);
  return v;
}

/* storeJiffiesLeft */
static void store_note_jiffies(uint8_t x, uint8_t jiffies, bool is_rest)
{
  MUS_SID_VOICE *vc     = &g_voices[x];
  vc->note_jiffies_left = jiffies;
  vc->vc_control        = (uint8_t) (vc->vc_control & 0xF6); /* clear gate + test bits */
  if (is_rest)
  {
    /* Mirrors "sec / ror WorkVoiceNoteTie,x": a real right-ROTATE
     * with carry=1 in, not a plain OR -- this also halves whatever
     * was already in note_tie (e.g. the tie flag) down by one bit
     * position as a side effect. */
    uint8_t old  = vc->note_tie;
    vc->note_tie = (uint8_t) ((old >> 1) | 0x80);
  }
  else
  {
    vc->vc_control = (uint8_t) (vc->vc_control | 0x01); /* gate on: trigger envelope */
  }
}

/* calculateNoteDuration, part 1: derive the jiffy count.
 * Returns false (after setting the error status) on an illegal duration.
 * Split out of calculate_note_duration() and written without a
 * "have_jiffies" flag: that flag + early returns made SDCC's optimizer
 * trip over error 110 ("conditional flow changed by optimizer"). */
static bool note_jiffies_from_duration(uint8_t x, uint8_t *out)
{
  MUS_SID_VOICE *vc        = &g_voices[x];
  uint8_t        dur_field = (uint8_t) ((vc->note_duration >> 2) & 0x07);
  uint8_t        j;

  if (dur_field == 0)
  {
    if (vc->note_duration & 0x80)
    {
      /* lookupTempo (tempo-table source) */
      if (g_tempo_table_value == 0)
      {
        illegal_duration_error();
        return false;
      }
      if (g_tempo_table_value & 0x3F)
      {
        illegal_duration_error();
        return false;
      }
      j = asl_rol_rol(g_tempo_table_value);
      if (j == 0)
      {
        illegal_duration_error();
        return false;
      }
    }
    else
    {
      if (g_tempo & 0x3C)
      {
        illegal_duration_error();
        return false;
      }
      j = asl_rol_rol(g_tempo);
      if (j == 0) j = 4;
    }
    *out = j;
    return true;
  }

  if (dur_field == 1)
  {
    if (vc->note_duration & 0x20)
      j = vc->utv_value;
    else
      j = g_utl_value;
    *out = j;
    return true;
  }

  {
    /* startNoteLenCalc -- see KNOWN GAPS note above */
    uint8_t flag = (uint8_t) (vc->note_duration & 0xA0);
    uint8_t y    = (uint8_t) (dur_field - 2);
    uint8_t val;

    if (flag == 0x80)
    {
      /* lookupTempoFromTbl */
      val = g_tempo_table_value;
      if (val == 0)
      {
        illegal_duration_error();
        return false;
      }
      for (; y != 0; y--)
      {
        uint8_t carry_out = (uint8_t) (val & 1);
        val               = (uint8_t) (val >> 1);
        if (carry_out)
        {
          illegal_duration_error();
          return false;
        }
      }
      *out = val;
      return true;
    }

    val = g_tempo;
    {
      uint8_t carry = (uint8_t) ((val != 0) ? 0 : 1);
      for (; y != 0; y--)
      {
        uint8_t new_carry = (uint8_t) (val & 1);
        val               = (uint8_t) ((val >> 1) | (uint8_t) (carry << 7));
        carry             = new_carry;
        if (carry)
        {
          illegal_duration_error();
          return false;
        }
      }
    }
    /* asm: "ldy $ff / sta $ff / beq storeJiffiesLeft" -- Z comes from the
     * dot FLAG, so an undotted note stores the rotated tempo as-is. */
    if (flag == 0)
    {
      *out = val;
      return true;
    }

    {
      uint8_t  half = (uint8_t) (val >> 1);
      uint16_t sum;
      if (val & 1)
      {
        illegal_duration_error();
        return false;
      }
      if (half == 0)
      {
        other_error();
        return false;
      }
      sum = (uint16_t) val + half;
      if (sum > 0xFF)
      {
        other_error();
        return false;
      }
      val = (uint8_t) sum;

      if (!(flag & 0x80))
      {
        *out = val;
        return true;
      }

      {
        uint8_t  half2 = (uint8_t) (half >> 1);
        uint16_t sum2;
        if (half & 1)
        {
          illegal_duration_error();
          return false;
        }
        sum2 = (uint16_t) val + half2;
        if (sum2 > 0xFF)
        {
          other_error();
          return false;
        }
        *out = (uint8_t) sum2;
        return true;
      }
    }
  }
}

/* calculateNoteDuration */
static void calculate_note_duration(uint8_t x, bool is_rest)
{
  MUS_SID_VOICE *vc = &g_voices[x];
  uint8_t        jiffies;

  vc->hold_time_jiffies_left = vc->hold_time;
  vc->note_tie               = (uint8_t) (vc->note_duration & 0x40);

  if (note_jiffies_from_duration(x, &jiffies))
  {
    store_note_jiffies(x, jiffies, is_rest);
  }
}

/* Prepare to play a note / note-frequency decode */
static void decode_note(uint8_t x, uint8_t cmd_byte, uint8_t opt_byte)
{
  MUS_SID_VOICE *vc         = &g_voices[x];
  uint8_t        voice_note = (uint8_t) (opt_byte & 0x07);

  vc->target_note_freq = vc->note_freq;
  vc->note_duration    = cmd_byte;
  vc->type_oct_note    = opt_byte;

  if (voice_note != 0)
  {
    int     octave          = (int) ((opt_byte >> 3) & 0x07) + (int8_t) vc->tps_d;
    uint8_t accidental_bits = (uint8_t) ((opt_byte >> 6) & 0x03);
    int8_t  accidental_mod;
    int     half_step;

    switch (accidental_bits)
    {
    case 0x01:
      accidental_mod = 1;
      break; /* Sharp */
    case 0x02:
      accidental_mod = 0;
      break; /* Normal */
    case 0x03:
      accidental_mod = -1;
      break; /* Flat */
    default:
      accidental_mod = 0;
      break;
    }

    half_step = g_half_steps_from_c[voice_note] + accidental_mod + (int8_t) vc->tps_half_steps;
    if (half_step < 0)
    {
      half_step += 12;
      octave++;
    }
    if (half_step >= 12)
    {
      half_step -= 12;
      octave--;
    }

    {
      uint16_t freq = g_note_freq[half_step];
      int      oct  = octave - 1;
      while (oct >= 0)
      {
        freq = (uint16_t) (freq >> 1);
        oct--;
      }
      vc->note_freq = (int16_t) (uint16_t) (freq + (uint16_t) vc->detune);
    }

    if (vc->note_duration != 0)
    {
      if (vc->portamento == 0)
      {
        vc->portamento_tmp   = 0;
        vc->target_note_freq = vc->note_freq;
      }
      else
      {
        bool old_ge_new = ((uint16_t) vc->target_note_freq >= (uint16_t) vc->note_freq);
        /* target keeps the previous pitch: the slide starts there */
        vc->portamento_tmp = (uint8_t) (old_ge_new ? 0xFF : 0x7F);
      }

      /* processTieNote: gated on the PREVIOUS note's tie/rest
       * state (note_tie hasn't been recomputed for THIS note
       * yet -- that happens inside calculate_note_duration). */
      if ((uint8_t) (vc->note_tie << 1) == 0)
      {
        if (vc->pulse_sweep != 0)
        {
          vc->pulse_width_applied = vc->pulse_width;
        }
        if (vc->auto_filter != 0)
        {
          g_filter_cutoff =
              (uint8_t) (vc->auto_filter + g_octave_for_cutoff[(uint8_t) octave & 0x07] +
                         g_half_step_for_cutoff[half_step]);
          g_filter_sweep_state = 0;
        }
        else if (vc->filter_sweep != 0)
        {
          g_filter_cutoff      = vc->filter_cutoff_vc;
          g_filter_sweep_state = 0;
        }
      }
    }
  }

  calculate_note_duration(x, voice_note == 0);
}

/* RouteCommand: bit-routing tree mirrored 1:1 via goto, using the same
 * label names as sidobj64.asm so it stays diffable against the source. */
static void route_command(uint8_t x, uint8_t cmd, uint8_t opt, MUS_SID_PTR *cur)
{
  MUS_SID_VOICE *vc = &g_voices[x];
  uint8_t        a  = cmd;
  uint8_t        c;

  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (!c) goto rc________0;
  goto rc________1;

  /* ---------------- "10" family: inline-data commands ---------------- */
rc________0:
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1); /* always 1 here */
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c) goto rc______110;
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c) goto rc_____1010_DTN;
  {
    /* P-W: pattern aaaa0010 */
    vc->pulse_width         = (int16_t) (((uint16_t) a << 8) | opt);
    vc->pulse_width_applied = vc->pulse_width;
    return;
  }

rc_____1010_DTN:
  {
    uint8_t sign = (uint8_t) (a & 1);
    uint8_t hi3  = (uint8_t) (a >> 1);
    if (sign) hi3 = (uint8_t) (hi3 | 0xF8);
    vc->detune = (int16_t) (((uint16_t) hi3 << 8) | opt);
    return;
  }

rc______110:
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c) goto rc_____1110;
  goto rc_____0110;

rc_____1110:
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c) goto rc____11110;
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c) goto rc___101110;
  if (a)
  {
    vc->hold_time = opt;
    return;
  } /* HLD */
  /* F-C */
  vc->filter_cutoff_vc = opt;
  g_filter_cutoff      = opt;
  return;

rc___101110:
  if (a)
  {
    vc->wav_scale = (int8_t) opt;
    return;
  } /* SCA */
  /* RTP */
  vc->tps_c = opt;
  if (opt == 0x5B)
  {
    vc->tps_d          = vc->tps_a;
    vc->tps_half_steps = vc->tps_b;
    return;
  }
  {
    uint8_t y7  = (uint8_t) (opt & 0x07);
    int     val = (int) (opt >> 3) - 0x0B + (int8_t) vc->tps_half_steps;
    if (val < 0)
    {
      if (val < -11)
      {
        val += 0x0C;
        vc->tps_d++;
      }
    }
    else
    {
      if (val >= 0x0C)
      {
        val -= 0x0C;
        vc->tps_d--;
      }
    }
    vc->tps_half_steps = (uint8_t) val;
    vc->tps_d          = (uint8_t) (vc->tps_d + (y7 - 3));
  }
  return;

rc____11110:
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c)
  {
    /* JIF -- deferred, see cia_timer_a note. No-op for now. */
    return;
  }
  /* MS# */
  vc->measure = (uint16_t) (((uint16_t) a << 8) | opt);
  return;

rc_____0110:
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (!c) goto rc____00110;
  goto rc____10110;

rc____00110:
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c) goto rc___100110;
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c) goto rc__1000110;
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c)
  {
    vc->vibrato_rate = opt;
    return;
  } /* VRT */
  /* TEM */
  g_tempo             = opt;
  g_tempo_table_value = g_tempo_table[(uint8_t) (opt >> 3)];
  return;

rc__1000110:
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (!c) /* FLG */
  {
    g_flag_status = opt;
    lyric_show_next();

    return;
  }
  /* PVD */
  if (opt == 0)
  {
    vc->pvd_a = 0;
    vc->pvd_c = 0;
    vc->pvd_d = 0;
  }
  else
  {
    vc->pulse_vibrato_depth = opt;
    if (vc->pvd_a == 0)
    {
      vc->pvd_a = opt;
      vc->pvd_b = 1;
    }
  }
  return;

rc___100110:
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c) goto rc__1100110;
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c) goto rc_10100110_TPS;
  vc->release_point = opt; /* PNT */
  return;

rc_10100110_TPS:
  {
    uint8_t half       = (uint8_t) (opt >> 1);
    uint8_t y2         = (uint8_t) (opt & 1);
    uint8_t low3       = (uint8_t) (half & 0x07);
    vc->tps_a          = (uint8_t) (low3 + g_tps_lookup_a[y2]);
    vc->tps_d          = vc->tps_a;
    vc->tps_b          = (uint8_t) ((half >> 3) + g_tps_lookup_b[y2]);
    vc->tps_half_steps = vc->tps_b;
    vc->tps_c          = 0x5B;
    return;
  }

rc__1100110:
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c)
  {
    g_max_modulation = opt;
    return;
  } /* MAX */
  vc->filter_sweep = (int8_t) opt; /* F-S */
  return;

rc____10110:
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c) goto rc___110110;
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c) goto rc__1010110;
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c)
  {
    vc->auto_filter = (int8_t) opt;
    return;
  } /* AUT */
  g_utl_value = opt; /* UTL */
  return;

rc__1010110:
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c)
  {
    vc->pulse_vibrato_rate = opt;
    return;
  } /* PVR */
  /* P-S */
  vc->pulse_sweep      = (int8_t) opt;
  vc->pulse_sweep_sign = ((int8_t) opt < 0) ? 0xFF : 0x00;
  return;

rc___110110:
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c) goto rc__1110110;
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c)
  {
    return;
  } /* AUX: no custom routine installed */
  /* HED */
  vc->hed_repeat_count  = opt;
  vc->hed_return_ptr    = *cur;
  vc->voice_for_hed_def = vc->voice_for_call_phrase;
  return;

rc__1110110:
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (c)
  {
    vc->utv_value = opt;
    return;
  } /* UTV */
  /* VDP */
  if (opt == 0)
  {
    vc->vibrato_depth_a = 0;
    vc->vibrato_depth_c = 0;
    vc->vibrato_depth_d = 0;
  }
  else
  {
    vc->vibrato_depth_f = opt;
    if (vc->vibrato_depth_a == 0)
    {
      vc->vibrato_depth_a = opt;
      vc->vibrato_depth_b = 1;
    }
  }
  return;

  /* ---------------- "01"/"11" family ---------------- */
rc________1:
  c = (uint8_t) (a & 1);
  a = (uint8_t) (a >> 1);
  if (!c) goto rc_______01;
  /* POR */
  vc->portamento = (int16_t) (((uint16_t) a << 8) | opt);
  return;

rc_______01:
  {
    /* For "01"-type commands, ALL routing and data comes from opt, not
     * from the remaining bits of cmd (verified: the first instruction
     * here is "pla", overwriting A with opt before any further shift). */
    uint8_t b = opt;
    uint8_t c2;

    c2 = (uint8_t) (b & 1);
    b  = (uint8_t) (b >> 1);
    if (c2) goto ro________1;
    c2 = (uint8_t) (b & 1);
    b  = (uint8_t) (b >> 1);
    if (c2) goto ro_______10;
    c2 = (uint8_t) (b & 1);
    b  = (uint8_t) (b >> 1);
    if (c2)
    {
      /* ATK/SUS family: b = opt>>3 here */
      uint8_t val4      = (uint8_t) ((opt >> 3) & 0x0F);
      uint8_t hi_nibble = (uint8_t) (val4 << 4);
      if (opt & 0x80)
      {
        vc->sus_release = (uint8_t) ((vc->sus_release & 0x0F) | hi_nibble);
      }
      else
      {
        vc->attack_decay = (uint8_t) ((vc->attack_decay & 0x0F) | hi_nibble);
      }
      return;
    }
    {
      /* DCY/REL: asm keeps the HIGH nibble ($F0 mask) and puts the new
       * 4-bit value in the low nibble. opt bit3 selects REL vs DCY. */
      uint8_t val4 = (uint8_t) ((opt >> 4) & 0x0F);
      if (opt & 0x08)
      {
        vc->sus_release = (uint8_t) ((vc->sus_release & 0xF0) | val4);
      }
      else
      {
        vc->attack_decay = (uint8_t) ((vc->attack_decay & 0xF0) | val4);
      }
      return;
    }
  }

ro________1:
  /* carry is still opt's bit0 (=1) here; always "taken" -- ro______110
   * (textually next in the original) is unreachable from here, only
   * from ro_______10. */
  goto ro________1b;

ro________1b:
  {
    uint8_t b = (uint8_t) (opt >> 1);
    uint8_t c2;
    c2 = (uint8_t) (b & 1);
    b  = (uint8_t) (b >> 1);
    if (c2) goto ro_______11;
    c2 = (uint8_t) (b & 1);
    b  = (uint8_t) (b >> 1);
    if (c2)
    {
      g_lfo_ramp_down = (uint8_t) (opt >> 3);
      return;
    } /* RDN */
    g_lfo_ramp_up = (uint8_t) (opt >> 3); /* RUP */
    return;
  }

ro_______11:
  {
    uint8_t b3 = (uint8_t) ((opt >> 2) & 1);
    if (!b3) goto ro______011;
    goto ro______111;
  }

ro______011:
  {
    /* 8-way selector (BMP/FLT/RNG/SNC/F-X/3-O/LFO/P&V), plus extended
     * DEF/CALL (phrases 16-23) as the fallback for sel 8-15. */
    uint8_t sel = (uint8_t) (opt >> 4);
    uint8_t on  = (uint8_t) ((opt >> 3) & 1);

    switch (sel)
    {
    case 0:
    { /* BMP */
      uint8_t vol = (uint8_t) (g_vol_and_filter & 0x0F);
      if (on)
      {
        if (vol != 0) g_vol_and_filter = (uint8_t) ((g_vol_and_filter & 0xF0) | (vol - 1));
      }
      else
      {
        if (vol != 0x0F) g_vol_and_filter = (uint8_t) ((g_vol_and_filter & 0xF0) | (vol + 1));
      }
      return;
    }
    case 1: /* FLT */
      if (on)
        g_filter_control = (uint8_t) (g_filter_control | g_voice_bit_mask[x]);
      else
        g_filter_control = (uint8_t) (g_filter_control & ~g_voice_bit_mask[x]);
      return;
    case 2: /* RNG */
      if (on)
        vc->vc_control |= 0x04;
      else
        vc->vc_control &= 0xFB;
      return;
    case 3: /* SNC */
      if (on)
        vc->vc_control |= 0x02;
      else
        vc->vc_control &= 0xFD;
      return;
    case 4: /* F-X */
      if (on)
        g_filter_control |= 0x08;
      else
        g_filter_control &= 0xF7;
      return;
    case 5: /* 3-O */
      if (on)
        g_vol_and_filter |= 0x80;
      else
        g_vol_and_filter &= 0x7F;
      return;
    case 6: /* LFO setter -- runtime stepping not yet ported, see KNOWN GAPS */
      g_lfo   = 0;
      g_lfo_a = 0;
      g_lfo_b = 1;
      g_lfo_c = on;
      return;
    case 7: /* P&V */
      vc->port_and_vibrato = on;
      return;
    default:
    { /* sel 8-15: extended DEF/CALL, phrase = (sel&7)|0x10 */
      uint8_t phrase = (uint8_t) ((sel & 0x07) | 0x10);
      if (on) goto do_call;
      goto do_def;
    do_call:
      {
        if (vc->phrase_call_sp == g_max_call_stack[x])
        {
          g_sid_status = 0x28;
          return;
        }
        {
          uint8_t sp                  = vc->phrase_call_sp;
          g_call_stack_return_ptr[sp] = *cur;
          g_call_stack_state[sp]      = vc->voice_for_call_phrase;
          vc->phrase_call_sp          = (uint8_t) (sp + 1);
        }
        if (g_phrase_def_ptr[phrase].seg == MUS_SID_SEG_NONE)
        {
          g_sid_status = 0x30;
          return;
        }
        *cur                      = g_phrase_def_ptr[phrase];
        vc->voice_for_call_phrase = g_phrase_unknown[phrase];
        return;
      }
    do_def:
      {
        g_phrase_def_ptr[phrase] = *cur;
        g_phrase_unknown[phrase] = vc->voice_for_call_phrase;
        if (vc->phrase_call_sp == g_max_call_stack[x])
        {
          g_sid_status = 0x28;
          return;
        }
        {
          uint8_t sp                      = vc->phrase_call_sp;
          g_call_stack_return_ptr[sp].seg = MUS_SID_SEG_NONE; /* DEF sentinel */
          vc->phrase_call_sp              = (uint8_t) (sp + 1);
        }
        return;
      }
    }
    }
  }

ro______111:
  {
    uint8_t b4 = (uint8_t) ((opt >> 3) & 1);
    if (b4) goto ro_____1111;
    {
      uint8_t b5 = (uint8_t) ((opt >> 4) & 1);
      if (b5)
      {
        /* F-M */
        uint8_t mode     = (uint8_t) (opt >> 5);
        uint8_t nibble   = (uint8_t) (mode << 4);
        g_vol_and_filter = (uint8_t) ((g_vol_and_filter & 0x8F) | (nibble & 0x70));
        return;
      }
    }
    /* WAV */
    {
      uint8_t waveform = (uint8_t) (opt >> 5);
      uint8_t nibble   = (uint8_t) ((waveform == 0 ? 0x08 : waveform) << 4);
      vc->vc_control   = (uint8_t) ((vc->vc_control & 0x0F) | nibble);
      return;
    }
  }

ro_____1111:
  {
    uint8_t b5 = (uint8_t) ((opt >> 4) & 1);
    if (!b5) goto ro____01111;
    vc->wav_src = (uint8_t) (opt >> 5); /* SRC */
    return;
  }

ro____01111:
  {
    uint8_t sel = (uint8_t) (opt >> 5);
    switch (sel)
    {
    case 0: /* TAL */
      if (vc->hed_repeat_count != 0)
      {
        vc->hed_repeat_count--;
        if (vc->hed_repeat_count == 0) return;
      }
      if (vc->voice_for_call_phrase != vc->voice_for_hed_def)
      {
        g_sid_status = 0x38;
        return;
      }
      *cur = vc->hed_return_ptr;
      return;
    case 1: /* END */
      if (vc->phrase_call_sp == g_min_call_stack[x])
      {
        g_sid_status = 0x20;
        return;
      }
      vc->phrase_call_sp--;
      {
        uint8_t sp = vc->phrase_call_sp;
        if (g_call_stack_return_ptr[sp].seg != MUS_SID_SEG_NONE)
        {
          *cur                      = g_call_stack_return_ptr[sp];
          vc->voice_for_call_phrase = g_call_stack_state[sp];
        }
      }
      return;
    case 2: /* HLT */
      g_sid_status ^= g_voice_bit_mask[x];
      vc->note_jiffies_left = 1;
      return;
    default:
    { /* DST, dst = sel & 3 */
      vc->wav_dst    = (uint8_t) (sel & 0x03);
      vc->dst_a      = 0;
      vc->dst_b      = 0;
      vc->dst_c      = 0;
      vc->dst_d      = 0;
      g_global_dst_a = 0;
      g_global_dst_b = 0;
      return;
    }
    }
  }

ro_______10:
  {
    uint8_t b2 = (uint8_t) ((opt >> 2) & 1);
    if (b2) goto ro______110;
    {
      uint8_t b3 = (uint8_t) ((opt >> 3) & 1);
      if (b3)
      {
        /* RES: pattern nnnn1010, nnnn = opt bits4-7 */
        uint8_t res      = (uint8_t) (opt >> 4);
        uint8_t nibble   = (uint8_t) (res << 4);
        g_filter_control = (uint8_t) ((g_filter_control & 0x0F) | nibble);
        return;
      }
    }
    /* CALL: pattern nnnn0010, phrase = opt bits4-7 (0-15) */
    {
      uint8_t phrase = (uint8_t) (opt >> 4);
      if (vc->phrase_call_sp == g_max_call_stack[x])
      {
        g_sid_status = 0x28;
        return;
      }
      {
        uint8_t sp                  = vc->phrase_call_sp;
        g_call_stack_return_ptr[sp] = *cur;
        g_call_stack_state[sp]      = vc->voice_for_call_phrase;
        vc->phrase_call_sp          = (uint8_t) (sp + 1);
      }
      if (g_phrase_def_ptr[phrase].seg == MUS_SID_SEG_NONE)
      {
        g_sid_status = 0x30;
        return;
      }
      *cur                      = g_phrase_def_ptr[phrase];
      vc->voice_for_call_phrase = g_phrase_unknown[phrase];
      return;
    }
  }

ro______110:
  {
    uint8_t b3 = (uint8_t) ((opt >> 3) & 1);
    if (b3)
    {
      /* VOL: pattern aaaa1110, aaaa = opt bits4-7 */
      uint8_t vol      = (uint8_t) (opt >> 4);
      g_vol_and_filter = (uint8_t) ((g_vol_and_filter & 0xF0) | vol);
      return;
    }
    /* DEF: pattern aaaa0110, phrase = opt bits4-7 (0-15) */
    {
      uint8_t phrase           = (uint8_t) (opt >> 4);
      g_phrase_def_ptr[phrase] = *cur;
      g_phrase_unknown[phrase] = vc->voice_for_call_phrase;
      if (vc->phrase_call_sp == g_max_call_stack[x])
      {
        g_sid_status = 0x28;
        return;
      }
      {
        uint8_t sp                      = vc->phrase_call_sp;
        g_call_stack_return_ptr[sp].seg = MUS_SID_SEG_NONE; /* DEF sentinel, see END */
        vc->phrase_call_sp              = (uint8_t) (sp + 1);
      }
      return;
    }
  }
}

/* DecodeCommand / ProcessCmdLoop */
static void decode_command_loop(uint8_t x)
{
  MUS_SID_VOICE *vc = &g_voices[x];

  for (;;)
  {
    uint8_t cmd_byte = ptr_read_u8(&vc->cmd_ptr);
    uint8_t opt_byte = ptr_read_u8(&vc->cmd_ptr);
    /* vc->cmd_ptr is now advanced exactly 2 bytes past this command,
     * matching the original's "adc #2 / sta WorkNxtCmd" -- this is
     * the position RouteCommand's HED/DEF/CALL/END/TAL read or
     * overwrite via the `cur` parameter below. */

    if ((cmd_byte & 0x03) == 0)
    {
      decode_note(x, cmd_byte, opt_byte);
      return;
    }
    route_command(x, cmd_byte, opt_byte, &vc->cmd_ptr);
    if (!(g_sid_status & g_voice_bit_mask[x]))
    {
      return; /* voice was turned off (HLT) */
    }
  }
}

/* ProcessVoice */
static void process_voice(uint8_t x)
{
  MUS_SID_VOICE *vc = &g_voices[x];
  bool           is_rest;
  bool           do_vibrato = true;

  vc->note_jiffies_left--;
  if (vc->note_jiffies_left == 0)
  {
    decode_command_loop(x);
    return;
  }

  is_rest = ((int8_t) vc->note_tie < 0);

  if (is_rest)
  {
    /* workNoteTieIsNegative */
    if (vc->port_and_vibrato == 0)
    {
      return;
    }
  }
  else
  {
    if (vc->note_tie == 0)
    {
      if (vc->hold_time_jiffies_left != 0)
      {
        vc->hold_time_jiffies_left--;
      }
      if (vc->hold_time_jiffies_left == 0)
      {
        if (vc->release_point >= vc->note_jiffies_left)
        {
          vc->vc_control &= 0xFE;
        }
      }
    }
    /* else (plain tie): skip straight to portamento */

    if (vc->portamento_tmp != 0)
    {
      bool     sliding_down = ((vc->portamento_tmp & 0x80) != 0);
      uint16_t new_target;
      bool     reached;

      if (!sliding_down)
      {
        new_target = (uint16_t) ((uint16_t) vc->target_note_freq + (uint16_t) vc->portamento);
        reached    = (new_target >= (uint16_t) vc->note_freq);
      }
      else
      {
        new_target = (uint16_t) ((uint16_t) vc->target_note_freq - (uint16_t) vc->portamento);
        reached    = ((uint16_t) vc->note_freq >= new_target);
      }
      vc->target_note_freq = (int16_t) new_target;
      if (reached)
      {
        vc->target_note_freq = vc->note_freq;
        vc->portamento_tmp   = 0;
      }
      if (vc->port_and_vibrato == 0)
      {
        do_vibrato = false; /* asm: portaMentoLogic3 -> pulseSweepLogic */
      }
    }
  }

  /* vibratoDepthLogic */
  if (do_vibrato && vc->vibrato_depth_a != 0)
  {
    int8_t step;
    vc->vibrato_depth_b--;
    if (vc->vibrato_depth_b != 0)
    {
      step = (int8_t) vc->vibrato_depth_a;
    }
    else if ((uint8_t) (vc->vibrato_depth_c | vc->vibrato_depth_d) != 0)
    {
      vc->vibrato_depth_b = vc->vibrato_depth_e;
      vc->vibrato_depth_a = (uint8_t) (0 - vc->vibrato_depth_a);
      step                = (int8_t) vc->vibrato_depth_a;
    }
    else
    {
      bool was_negative   = ((int8_t) vc->vibrato_depth_a < 0);
      vc->vibrato_depth_e = vc->vibrato_rate;
      vc->vibrato_depth_b = vc->vibrato_rate;
      vc->vibrato_depth_a =
          was_negative ? (uint8_t) (0 - vc->vibrato_depth_f) : vc->vibrato_depth_f;
      step = (int8_t) vc->vibrato_depth_a;
    }
    {
      int16_t sum = (int16_t) (((int16_t) (int8_t) vc->vibrato_depth_d << 8) | vc->vibrato_depth_c);
      sum         = (int16_t) (sum + step);
      vc->vibrato_depth_c = (uint8_t) (sum & 0xFF);
      vc->vibrato_depth_d = (uint8_t) ((sum >> 8) & 0xFF);
    }
  }

  /* pulseSweepLogic (not on rests) */
  if (!is_rest && vc->pulse_sweep != 0)
  {
    uint16_t pw = (uint16_t) ((int16_t) vc->pulse_width_applied +
                              (int16_t) (((int16_t) (int8_t) vc->pulse_sweep_sign << 8) |
                                         (uint8_t) vc->pulse_sweep));
    vc->pulse_width_applied = (int16_t) pw;
  }

  /* pvdLogic: runs for rests too */
  if (vc->pvd_a != 0)
  {
    int8_t step;
    vc->pvd_b--;
    if (vc->pvd_b != 0)
    {
      step = (int8_t) vc->pvd_a;
    }
    else if ((uint8_t) (vc->pvd_c | vc->pvd_d) != 0)
    {
      vc->pvd_b = vc->pcd_state;
      vc->pvd_a = (uint8_t) (0 - vc->pvd_a);
      step      = (int8_t) vc->pvd_a;
    }
    else
    {
      bool was_negative = ((int8_t) vc->pvd_a < 0);
      vc->pcd_state     = vc->pulse_vibrato_rate;
      vc->pvd_b         = vc->pulse_vibrato_rate;
      vc->pvd_a = was_negative ? (uint8_t) (0 - vc->pulse_vibrato_depth) : vc->pulse_vibrato_depth;
      step      = (int8_t) vc->pvd_a;
    }
    {
      int16_t sum = (int16_t) (((int16_t) (int8_t) vc->pvd_d << 8) | vc->pvd_c);
      sum         = (int16_t) (sum + step);
      vc->pvd_c   = (uint8_t) (sum & 0xFF);
      vc->pvd_d   = (uint8_t) ((sum >> 8) & 0xFF);
    }
  }

  if ((int8_t) vc->note_tie < 0)
  {
    return; /* checkForNoteTie: rest, skip filter sweep */
  }

  /* filterSweepLogic */
  if (vc->filter_sweep != 0)
  {
    uint8_t  y         = ((int8_t) vc->filter_sweep < 0) ? 1 : 0;
    uint16_t sum       = (uint16_t) ((uint8_t) vc->filter_sweep + g_filter_sweep_state);
    uint8_t  pushed    = (uint8_t) (sum & 0xFF);
    uint8_t  carry_out = (uint8_t) (sum >> 8);
    uint16_t combined;
    g_filter_sweep_state = (uint8_t) (pushed & 0x07);
    combined             = (uint16_t) ((((uint16_t) carry_out << 8) | pushed) >> 3);
    g_filter_cutoff = (uint8_t) ((combined + g_filter_lookup_value[y] + g_filter_cutoff) & 0xFF);
  }
}

/* Command: LFO ramp-up step (lFORampupLogic). Split from lfo_step() into
 * its own function, rather than goto, to keep C89 block-scoping simple. */
static void lfo_ramp_up_logic(void)
{
  if (g_lfo_ramp_up == 0)
  {
    lfo_ramp_down_logic();
    return;
  }
  {
    uint16_t sum = (uint16_t) (g_lfo_ramp_up + g_lfo);
    if (sum <= 0xFF && (uint8_t) sum <= g_max_modulation)
    {
      g_lfo = (uint8_t) sum;
      return;
    }
    g_lfo_a = 0;
    if (g_lfo_ramp_down == 0)
    {
      g_lfo = 0;
      return;
    }
    g_lfo_a = 1;
    g_lfo   = (uint8_t) (g_lfo - g_lfo_ramp_down);
  }
}

static void lfo_ramp_down_logic(void)
{
  bool    borrow = (g_lfo < g_lfo_ramp_down);
  uint8_t result = (uint8_t) (g_lfo - g_lfo_ramp_down);
  if (!borrow)
  {
    g_lfo = result;
    return;
  }
  g_lfo_a = 0;
  if (g_lfo_ramp_up != 0)
  {
    g_lfo = g_lfo_ramp_up;
    return;
  }
  g_lfo_a = 1;
  g_lfo   = g_max_modulation;
}

/* Global LFO stepper. LFOC!=0 ("LFO" command set to pulse mode) uses a
 * simple two-state square wave (lFOBLogic); otherwise a configurable
 * ramp-up/ramp-down triangle-ish wave (lFORampupLogic/lfoRampdownLogic). */
static void lfo_step(void)
{
  if (g_lfo_c != 0)
  {
    g_lfo_b--;
    if (g_lfo_b != 0) return;
    if (g_lfo_a != 0)
    {
      g_lfo_a--;
      g_lfo_b = (g_lfo_ramp_up != 0) ? g_lfo_ramp_up : 0x20;
      g_lfo   = g_max_modulation;
    }
    else
    {
      g_lfo_a = 1;
      g_lfo_b = (g_lfo_ramp_down != 0) ? g_lfo_ramp_down : 0x20;
      g_lfo   = 0;
    }
    return;
  }

  if ((uint8_t) (g_lfo_ramp_up | g_lfo_ramp_down) == 0) return;

  if (g_lfo_a == 0)
  {
    lfo_ramp_up_logic();
  }
  else if (g_lfo_ramp_down == 0)
  {
    lfo_ramp_up_logic();
  }
  else
  {
    lfo_ramp_down_logic();
  }
}

/* voiceWavDstLogic: reads each voice's selected modulation source
 * (soft LFO / OSC3 / ENV3), scales it by wav_scale, and routes the
 * scaled 16-bit value into the destination accumulator that the next
 * register writeout will add in (frequency / pulse width / filter). */
static void dst_distribute(void)
{
  uint8_t x;
  for (x = 0; x < MUS_SID_NUM_VOICES; x++)
  {
    MUS_SID_VOICE *vc = &g_voices[x];
    uint8_t        lo, hi;
    uint8_t        src_val;

    if (vc->wav_dst == 0) continue;

    src_val = (vc->wav_src == 0)   ? g_lfo
              : (vc->wav_src == 1) ? g_oscillator_voice3
                                   : g_env_gen_output_voice3;
    lo      = src_val;
    hi      = 0;

    if (vc->wav_scale > 0)
    {
      int8_t n = vc->wav_scale;
      for (; n != 0; n--)
      {
        uint8_t carry = (uint8_t) (lo >> 7);
        lo            = (uint8_t) (lo << 1);
        hi            = (uint8_t) ((hi << 1) | carry);
      }
    }
    else if (vc->wav_scale < 0)
    {
      uint8_t n = (uint8_t) (-vc->wav_scale);
      for (; n != 0; n--)
      {
        lo = (uint8_t) (lo >> 1);
      }
    }

    switch (vc->wav_dst)
    {
    case 1:
      vc->dst_a = lo;
      vc->dst_b = hi;
      break;
    case 2:
      vc->dst_c = lo;
      vc->dst_d = hi;
      break;
    default:
      g_global_dst_a = lo;
      g_global_dst_b = hi;
      break;
    }
  }
}

/* Tick entry point. Order matters and mirrors the original IRQ handler
 * exactly: write SID registers first (using state left over from the
 * previous tick), THEN read OSC3/ENV3, THEN run ProcessVoice for each
 * voice (which advances/decodes commands and updates vibrato/portamento
 * state for the NEXT tick), THEN step the LFO, THEN redistribute DST --
 * all of which feed the register writeout on the NEXT call. */
static void mus_sid_tick(void)
{
  uint8_t v;

  /* Filter cutoff blend (global, feeds $D415/$D416) */
  {
    uint16_t sum       = (uint16_t) (g_filter_sweep_state + g_global_dst_a);
    uint8_t  lo3       = (uint8_t) (sum & 0x07);
    uint8_t  carry1    = (uint8_t) (sum >> 8);
    uint16_t hi16      = (uint16_t) (((uint16_t) (g_global_dst_b + carry1) << 8) | (uint8_t) sum);
    uint16_t shifted   = (uint16_t) (hi16 >> 3);
    uint8_t  cutoff_hi = (uint8_t) ((shifted + g_filter_cutoff) & 0xFF);
    SID_WRITE(SID_REG_FILTER_CUTOFF_LO, lo3);
    SID_WRITE(SID_REG_FILTER_CUTOFF_HI, cutoff_hi);
  }

  /* applyToSIDRegsLoop: freq/pulse/ADSR/control registers, built from
   * target_note_freq + vibrato + DST (frequency), and
   * pulse_width_applied + PVD + DST (pulse width). */
  for (v = 0; v < MUS_SID_NUM_VOICES; v++)
  {
    MUS_SID_VOICE *vc = &g_voices[v];
    if (!(g_sid_status & g_voice_bit_mask[v])) continue;

    {
      uint16_t vib = (uint16_t) (((uint16_t) vc->vibrato_depth_d << 8) | vc->vibrato_depth_c);
      uint16_t dst = (uint16_t) (((uint16_t) vc->dst_b << 8) | vc->dst_a);
      uint16_t freq_final = (uint16_t) ((uint16_t) vc->target_note_freq + vib + dst);
      SID_WRITE(SID_VOICE_BASE(v) + SID_REG_FREQ_LO, (uint8_t) freq_final);
      SID_WRITE(SID_VOICE_BASE(v) + SID_REG_FREQ_HI, (uint8_t) (freq_final >> 8));
    }
    {
      uint16_t pvd         = (uint16_t) (((uint16_t) vc->pvd_d << 8) | vc->pvd_c);
      uint16_t dst         = (uint16_t) (((uint16_t) vc->dst_d << 8) | vc->dst_c);
      uint16_t pulse_final = (uint16_t) ((uint16_t) vc->pulse_width_applied + pvd + dst);
      SID_WRITE(SID_VOICE_BASE(v) + SID_REG_PW_LO, (uint8_t) pulse_final);
      SID_WRITE(SID_VOICE_BASE(v) + SID_REG_PW_HI, (uint8_t) (pulse_final >> 8));
    }
    SID_WRITE(SID_VOICE_BASE(v) + SID_REG_ATTACK_DECAY, vc->attack_decay);
    SID_WRITE(SID_VOICE_BASE(v) + SID_REG_SUSTAIN_RELEASE, vc->sus_release);
  }
  for (v = 0; v < MUS_SID_NUM_VOICES; v++)
  {
    MUS_SID_VOICE *vc = &g_voices[v];
    if (g_sid_status & g_voice_bit_mask[v])
    {
      SID_WRITE(SID_VOICE_BASE(v) + SID_REG_CONTROL, vc->vc_control);
    }
  }
  SID_WRITE(SID_REG_FILTER_RES_ROUTE, g_filter_control);
  SID_WRITE(SID_REG_MODE_VOLUME, g_vol_and_filter);

  /* OSC3 / ENV3 readback, used by SRC when wav_src selects them */
  g_oscillator_voice3     = SID_READ(SID_REG_OSC3);
  g_env_gen_output_voice3 = SID_READ(SID_REG_ENV3);

  /* ProcessVoice per voice: advances/decodes commands, updates
   * vibrato/portamento/pulse-sweep/filter-sweep state for next tick */
  for (v = 0; v < MUS_SID_NUM_VOICES; v++)
  {
    if (g_sid_status & g_voice_bit_mask[v])
    {
      process_voice(v);
      if (g_sid_status & SIDSTAT_ERROR_MASK)
      {
        return; /* fatal error: stop, matching CleanUpAndExitIRQ */
      }
    }
  }

  lfo_step();
  dst_distribute();
}

/* Convert one PETSCII byte of a .WDS lyric text to MSX ASCII.  Returns 0
 * for "drop" (color codes, cursor/control codes, graphics).  DEL ($14) and
 * line ends ($0D) are handled by the callers.
 *
 * .WDS text uses unshifted letters ($41-$5A) as CAPITALS and shifted letters
 * ($C1-$DA) as lowercase (verified on real files: "Never" = $4E $C5 $D6 $C5
 * $D2).  Set SIDPLAYER_MIXED_CASE to 0 to fold everything to capitals.
 * (The credits in the .MUS use a different charset; see init_song.) */
static char petscii_to_msx(uint8_t c)
{
  if (c >= 0x20 && c <= 0x3F)
    return (char) c; /* space ! " # $ % & ' ( ) * + , - . / 0-9 : ; < = > ? */
  if (c == 0x40) return '@';
  if (c >= 0x41 && c <= 0x5A) return (char) c; /* unshifted letters -> A-Z */
  if (c == 0x5B) return '[';
  if (c == 0x5C) return '#'; /* pound sign */
  if (c == 0x5D) return ']';
  if (c == 0x5E) return '^';  /* up arrow */
  if (c == 0x5F) return '_';  /* left arrow */
  if (c == 0xA0) return ' ';  /* shifted space */
  if (c >= 0xC1 && c <= 0xDA) /* shifted letters */
#if SIDPLAYER_MIXED_CASE
    return (char) (c - 0x60); /* -> a-z */
#else
    return (char) (c - 0x80); /* -> A-Z */
#endif
  return 0; /* colors, cursor codes, graphics */
}

/* Printable PETSCII graphics glyph (as opposed to a zero-width color/control code) */
static bool petscii_is_glyph(uint8_t c)
{
  return (c >= 0x60 && c <= 0x7F) || c >= 0xA1;
}

/* =========================================================
 * File loading into segments
 * ========================================================= */

static bool load_file_data(void)
{
  g_current_segment = 0;
  /* the main song lives in the framework's initial segment; a .STR needs its own */
  g_segment_list[g_current_segment] = (g_c == &g_ctx[0])
                                          ? g_player_interface->memory_get_initial_segment()
                                          : g_player_interface->memory_allocate_segment();
  g_player_interface->memory_activate_segment(g_segment_list[g_current_segment++]);

  uint16_t bytes_read;
  do
  {
    bytes_read = g_player_interface->file_read_to_segment(0, SONG_DATA_SIZE);

    if (bytes_read == SONG_DATA_SIZE)
    {
      g_segment_list[g_current_segment] = g_player_interface->memory_allocate_segment();
      g_player_interface->memory_activate_segment(g_segment_list[g_current_segment++]);
    }
  } while (bytes_read == SONG_DATA_SIZE);

  g_num_segments = g_current_segment;

  g_current_segment = 0;
  g_player_interface->memory_activate_segment(g_segment_list[g_current_segment]);
  g_mapped_segment = g_segment_list[0];

  return true;
}

/* Build "name.EXT" from "name.MUS".  Returns false if the name has no 3-letter extension. */
static bool build_companion_name(char *dst, uint8_t dst_size, const char *mus_name, char e1,
                                 char e2, char e3)
{
  uint8_t len;

  strncpy(dst, mus_name, dst_size - 1);
  dst[dst_size - 1] = '\0';
  len               = (uint8_t) strlen(dst);
  if (len < 4 || dst[len - 4] != '.') return false;
  dst[len - 3] = e1;
  dst[len - 2] = e2;
  dst[len - 1] = e3;
  return true;
}

/* Optional .STR: same file format as a .MUS, holding the song for SID
 * voices 4-6.  It is played by a second player instance on the second chip. */
static bool load_str(const char *mus_name)
{
  char str_name[80];

  g_has_str = false;

  if (!build_companion_name(str_name, sizeof(str_name), mus_name, 'S', 'T', 'R')) return false;
  if (!g_player_interface->file_exists(str_name)) return false;

  g_c                 = &g_ctx[1];
  g_c->sid_reg_offset = MUS_SID2_REG_OFFSET;

  g_player_interface->file_open(str_name);
  g_has_str = load_file_data();
  g_player_interface->file_close();

  if (g_has_str) g_player_interface->use_audio_type(AUDIO_TYPE_SID_DUAL);

  g_c = &g_ctx[0];
  return g_has_str;
}

/* Finish the current lyric line. The lyric segment must be mapped.
 * *line points at the line being closed; on success it advances to the next
 * slot (pointer add, so this does not pull in a multiply). Returns true
 * when the line table is full. */
static bool lyric_commit(char **line, uint8_t *line_pos, uint8_t *line_idx)
{
  char *l = *line;

  while (*line_pos > 0 && l[*line_pos - 1] == ' ') /* trim trailing spaces */
    (*line_pos)--;
  l[*line_pos] = '\0';
  (*line_idx)++;
  *line_pos = 0;
  if (*line_idx >= MUS_SID_LYRIC_MAX_LINES) return true;
  *line += MUS_SID_LYRIC_LINE_LEN;
  return false;
}

/* Copy lyric line g_lyric_current into the player page and hand that
 * pointer to the framework. Page 2 is restored to the song segment before
 * set_message(), so the framework may keep the pointer. */
static void lyric_show_next(void)
{
  uint8_t prev;
  char   *src;
  uint8_t i;

  if (!g_has_lyrics || g_lyric_segment == MUS_SID_SEG_NONE) return;
  if (g_lyric_current >= g_lyric_line_count) return;

  prev = g_mapped_segment;
  g_player_interface->memory_activate_segment(g_lyric_segment);
  src = (char *) (SONG_BASE + (uint16_t) g_lyric_current * MUS_SID_LYRIC_LINE_LEN);
  for (i = 0; i < MUS_SID_LYRIC_LINE_LEN; i++)
  {
    char ch        = src[i];
    g_lyric_msg[i] = ch;
    if (ch == 0) break;
  }
  if (prev != MUS_SID_SEG_NONE) g_player_interface->memory_activate_segment(prev);
  g_mapped_segment = prev;

  g_player_interface->set_message(g_lyric_msg);
  g_lyric_current++;
}

/* Optional .WDS: lyrics, PETSCII text, lines separated by $0D, ends with 0.
 *
 * Stored in a dedicated segment at SONG_BASE, not in the player page.
 * Line 0 is the song title and is never shown.  Every following line is
 * shown by one FLG command (FLG number k shows line k), BLANK LINES
 * INCLUDED -- a blank line clears the display and consumes a FLG.
 * (Checked against three songs: FLG counts equal the number of lines from
 * line 1 on, e.g. 67 FLGs for lines 1-67.) */
static bool load_wds(const char *mus_name)
{
  char     wds_name[80];
  uint8_t  buf[256];
  uint16_t bytes_read;
  uint16_t i; /* 16 bit: bytes_read can be 256 (uint8_t would never end) */
  uint8_t  line_pos = 0;
  uint8_t  line_idx = 0;
  char    *line;
  bool     full = false;

  g_has_lyrics       = false;
  g_lyric_line_count = 0;
  g_lyric_current    = 0;
  g_lyric_segment    = MUS_SID_SEG_NONE;

  if (!build_companion_name(wds_name, sizeof(wds_name), mus_name, 'W', 'D', 'S')) return false;
  if (!g_player_interface->file_exists(wds_name)) return false;

  g_player_interface->file_open(wds_name);

  /* Not recorded in g_segment_list: ptr_read walks that list as song data. */
  g_lyric_segment = g_player_interface->memory_allocate_segment();
  g_player_interface->memory_activate_segment(g_lyric_segment);
  g_mapped_segment = g_lyric_segment;
  line             = (char *) SONG_BASE;

  do
  {
    bytes_read = g_player_interface->file_read(buf, sizeof(buf));
    /* file_read may touch the mapper; the line pointer is an address at
     * SONG_BASE and is only valid while the lyric segment is mapped. */
    g_player_interface->memory_activate_segment(g_lyric_segment);
    g_mapped_segment = g_lyric_segment;

    for (i = 0; i < bytes_read && !full; i++)
    {
      uint8_t c = buf[i];
      char    ch;

      if (c == 0x0D || c == 0x8D) /* end of line (blank lines are kept) */
      {
        full = lyric_commit(&line, &line_pos, &line_idx);
        continue;
      }
      if (c == 0x14) /* DEL */
      {
        if (line_pos > 0) line_pos--;
        continue;
      }

      ch = petscii_to_msx(c);
      if (ch == 0) continue; /* colors, NUL terminator, ... */

      /* line full: wrap, but do not lose the current character */
      if (line_pos >= MUS_SID_LYRIC_LINE_LEN - 1)
      {
        full = lyric_commit(&line, &line_pos, &line_idx);
        if (full) break;
      }
      line[line_pos++] = ch;
    }
  } while (bytes_read == sizeof(buf) && !full);

  /* Flush any remaining characters as the last line */
  if (!full && line_pos > 0) lyric_commit(&line, &line_pos, &line_idx);

  g_player_interface->file_close();

  g_lyric_line_count = line_idx;
  g_has_lyrics       = (g_lyric_line_count > 0);

  /* skip line 0 (title) */
  g_lyric_current = (g_lyric_line_count > 1) ? 1 : 0;

  /* The song page is no longer mapped. init_song() must page it back in. */
  g_mapped_segment = MUS_SID_SEG_NONE;

  return g_has_lyrics;
}