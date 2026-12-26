/*
 * AGD: HERAD (Herbulot AdLib System) player implementation for RoboPlay
 */

#include <string.h>

#include "opl.h"

#include "player_interface.h"
#include "agd.h"

static void reset_voice(const uint8_t c);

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
  return "HERAD Player v1.0 by RoboSoft";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
const char *get_song_title(void)
{
  return "-";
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
  if (g_agd) return g_v2 ? "HERAD System AGD, version 2" : "HERAD System AGD, version 1";

  return g_v2 ? "HERAD System SDB, version 2" : "HERAD System SDB, version 1";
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
  return 200.299f;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified HERAD file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char *const file_name)
{
  uint8_t  i, voices;
  uint16_t inst_offset, first_track, start, next;
  uint32_t count, source;
  uint8_t  buffer[HERAD_INST_SIZE];
  uint8_t  j;

  g_segment_valid = false;

  if (!read_file(file_name) || !unpack()) return false;

  if (g_file_size < HERAD_HEAD_SIZE) return false;

  inst_offset = peek_word(g_song_segments, 0);
  if (g_file_size < inst_offset) return false;

  count = (g_file_size - inst_offset) / HERAD_INST_SIZE;
  if (!count) return false; /* M32 files are not supported */
  g_number_of_insts = (count > 255) ? 255 : count;

  first_track = peek_word(g_song_segments, 2);
  if (first_track != 0x32 && first_track != 0x52) return false;
  g_agd = (first_track == 0x52);

  g_speed = peek_word(g_song_segments, 0x32);
  if (!g_speed) return false;
  if (g_speed < 256) g_speed = 256;

  voices             = g_agd ? HERAD_MAX_CHANNELS : HERAD_NUM_VOICES;
  g_number_of_tracks = 0;
  for (i = 0; i < voices; i++)
  {
    start = peek_word(g_song_segments, 2 + i * 2);
    if (!start) break;

    next = peek_word(g_song_segments, 4 + i * 2);
    next = next ? next + 2 : inst_offset;
    start += 2;

    if (start > next || next > g_file_size) return false;

    g_track[i].start = start;
    g_track[i].end   = next;
    g_number_of_tracks++;
  }

  /* Move the instruments into their own segment */
  g_inst_segment  = g_player_interface->memory_allocate_segment();
  g_segment_valid = false; /* in case allocating changes the active segment */
  g_v2            = false;
  source          = inst_offset;
  for (i = 0; i < g_number_of_insts; i++)
  {
    for (j = 0; j < HERAD_INST_SIZE; j++, source++)
    {
      select_segment(g_song_segments[(uint8_t) (source >> 14)]);
      buffer[j] = *(uint8_t *) (SONG_BASE_ADDRESS + ((uint16_t) source & (SONG_DATA_SIZE - 1)));
    }

    if ((int8_t) buffer[0] == -1) g_v2 = true;

    select_segment(g_inst_segment);
    memcpy((void *) (SONG_BASE_ADDRESS + (uint16_t) i * HERAD_INST_SIZE), buffer, HERAD_INST_SIZE);
  }

  if (!g_v2) g_v2 = detect_v2();

  g_player_interface->use_audio_type(g_agd ? AUDIO_TYPE_OPL3 : AUDIO_TYPE_OPL2);

  return true;
}

/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(const uint8_t subsong)
{
  uint8_t i;

  /* No subsongs in this format */
  subsong;

  /* Silence all voices and drop the patches of the previous song */
  for (i = 0; i < (g_agd ? HERAD_MAX_CHANNELS : HERAD_NUM_VOICES); i++)
    reset_voice(i);

  OPL_1_WRITE(OPL_REG_TEST, 0x20);                         /* Enable waveform select */
  OPL_1_WRITE(OPL_REG_PERCUSSION, 0x00);                   /* No percussion mode */
  OPL_1_WRITE(OPL_REG_KBD_SPLIT, 0x40);                    /* Note select */
  if (g_agd) OPL_2_WRITE(OPL_REG_CONNECTION_SELECT, 0x00); /* No 4-op */

  g_segment_valid = false;

  for (i = 0; i < g_number_of_tracks; i++)
  {
    g_track[i].pos     = g_track[i].start;
    g_track[i].counter = 0;
    g_track[i].ticks   = 0;

    g_channel[i].program   = 0;
    g_channel[i].note      = 0;
    g_channel[i].keyon     = false;
    g_channel[i].bend      = HERAD_BEND_CENTER;
    g_channel[i].slide_dur = 0;

    load_instrument(i, 0);
  }

  g_timer    = 0;
  g_song_end = false;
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
  /* wSpeed is an 8.8 fixed point divider on the 200.299Hz refresh rate */
  if (g_timer >= 256)
  {
    g_timer -= 256;
  }
  else
  {
    g_timer += g_speed - 256;
    g_segment_valid = false;
    process_events();
  }

  return !g_song_end;
}

/* =========================================================
 * Support functions
 * ========================================================= */

/* ------------------------------------------------------------------------
 * Data access. Everything that touches files or mapper segments while
 * loading and playing goes through these helpers.
 * --------------------------------------------------------------------- */

static void select_segment(const uint8_t segment)
{
  if (!g_segment_valid || segment != g_current_segment)
  {
    g_player_interface->memory_activate_segment(segment);
    g_current_segment = segment;
    g_segment_valid   = true;
  }
}

/* Song data below 64KB (all tracks, and all compressed input) */
static uint8_t peek(const uint8_t *segments, const uint16_t pos)
{
  select_segment(segments[(uint8_t) (pos >> 8) >> 6]);
  return *(uint8_t *) (SONG_BASE_ADDRESS + (pos & (SONG_DATA_SIZE - 1)));
}

static uint16_t peek_word(const uint8_t *segments, const uint16_t pos)
{
  uint8_t low = peek(segments, pos);
  return low | ((uint16_t) peek(segments, pos + 1) << 8);
}

static uint8_t song_byte(const uint16_t pos)
{
  return peek(g_song_segments, pos);
}

/* Reads the whole file into song segments */
static bool read_file(const char *const file_name)
{
  uint16_t offset = 0;
  uint16_t bytes_read;
  uint8_t  index = 0;

  g_raw_segments[0] = g_player_interface->memory_get_initial_segment();
  g_file_size       = 0;

  g_player_interface->file_open(file_name);
  select_segment(g_raw_segments[0]);

  for (;;)
  {
    bytes_read = g_player_interface->file_read_to_segment(offset, SONG_DATA_SIZE - offset);
    if (!bytes_read) break;

    g_file_size += bytes_read;
    if (g_file_size > HERAD_MAX_SIZE) break;

    offset += bytes_read;
    if (offset == SONG_DATA_SIZE)
    {
      g_raw_segments[++index] = g_player_interface->memory_allocate_segment();
      select_segment(g_raw_segments[index]);
      offset = 0;
    }
  }

  g_player_interface->file_close();

  return g_file_size >= HERAD_MIN_SIZE && g_file_size <= HERAD_MAX_SIZE;
}

/* ------------------------------------------------------------------------
 * HSQ and SQX decompression, from the raw segments into the out segments
 * --------------------------------------------------------------------- */

static uint8_t src_byte(void)
{
  if (g_src_pos >= g_src_end)
  {
    g_unpack_error = true;
    return 0;
  }
  return peek(g_raw_segments, g_src_pos++);
}

static uint16_t src_word(void)
{
  uint8_t low = src_byte();
  return low | ((uint16_t) src_byte() << 8);
}

static void dst_byte(const uint8_t value)
{
  uint8_t index = (uint8_t) (g_dst_pos >> 8) >> 6;

  /* Unpacked data is limited to 65535 bytes */
  if (g_dst_pos == 0xFFFF)
  {
    g_unpack_error = true;
    return;
  }

  if (index == g_out_segment_count)
    g_out_segments[g_out_segment_count++] = g_player_interface->memory_allocate_segment();

  select_segment(g_out_segments[index]);
  *(uint8_t *) (SONG_BASE_ADDRESS + (g_dst_pos & (SONG_DATA_SIZE - 1))) = value;
  g_dst_pos++;
}

static void dst_copy(const uint16_t distance, uint16_t count)
{
  if (distance > g_dst_pos)
  {
    g_unpack_error = true;
    return;
  }

  while (count-- && !g_unpack_error)
    dst_byte(peek(g_out_segments, g_dst_pos - distance));
}

static uint8_t hsq_bit(void)
{
  uint8_t bit;

  if (!g_queue_bits)
  {
    g_queue      = src_word();
    g_queue_bits = 16;
  }
  bit = g_queue & 1;
  g_queue >>= 1;
  g_queue_bits--;

  return bit;
}

static bool hsq_unpack(void)
{
  uint16_t distance, count, word;
  uint16_t out_size = peek_word(g_raw_segments, 0);

  g_src_pos    = 6;
  g_queue_bits = 0;

  while (!g_unpack_error)
  {
    if (hsq_bit())
    {
      dst_byte(src_byte());
      continue;
    }

    if (hsq_bit())
    {
      word     = src_word();
      distance = 8192 - (word >> 3);
      count    = word & 7;
      if (!count) count = src_byte();
      if (!count) break;
    }
    else
    {
      count = hsq_bit() << 1;
      count += hsq_bit();
      distance = 256 - src_byte();
    }

    dst_copy(distance, count + 2);
  }

  return !g_unpack_error && out_size && g_dst_pos == out_size;
}

static uint8_t sqx_bit(void)
{
  uint8_t bit = g_queue & 1;
  g_queue >>= 1;

  if (!g_queue)
  {
    uint8_t previous = bit;

    g_queue = src_word();
    bit     = g_queue & 1;
    g_queue >>= 1;
    if (previous) g_queue |= 0x8000;
  }

  return bit;
}

static bool sqx_unpack(void)
{
  uint8_t  modes[3];
  uint8_t  mode, shift, i;
  uint16_t count, word;

  for (i = 0; i < 3; i++)
    modes[i] = peek(g_raw_segments, 2 + i);
  shift = peek(g_raw_segments, 5);

  g_src_pos = 6;
  g_queue   = 1;

  while (!g_unpack_error)
  {
    if (!sqx_bit())
      mode = modes[0];
    else
      mode = sqx_bit() ? modes[2] : modes[1];

    if (mode == 0)
    {
      dst_byte(src_byte());
    }
    else if (mode == 1)
    {
      count = sqx_bit() << 1;
      count |= sqx_bit();
      dst_copy(256 - src_byte(), count + 2);
    }
    else
    {
      word  = src_word();
      count = word & ((1U << shift) - 1);
      if (!count) count = src_byte();
      if (!count) return !g_unpack_error && g_dst_pos;

      dst_copy((1U << (16 - shift)) - (word >> shift), count + 2);
    }
  }

  return false;
}

static bool unpack(void)
{
  uint8_t header[HERAD_MIN_SIZE];
  uint8_t checksum = 0;
  uint8_t i;

  g_compression   = HERAD_COMP_NONE;
  g_song_segments = g_raw_segments;

  for (i = 0; i < HERAD_MIN_SIZE; i++)
  {
    header[i] = peek(g_raw_segments, i);
    checksum += header[i];
  }

  if (!header[2] && checksum == 0xAB && peek_word(g_raw_segments, 3) == g_file_size)
    g_compression = HERAD_COMP_HSQ;
  else if (header[2] <= 2 && header[3] <= 2 && header[4] <= 2 && header[5] && header[5] <= 15)
    g_compression = HERAD_COMP_SQX;
  else
    return true;

  if (g_file_size > 0xFFFF) return false;

  g_src_end           = g_file_size;
  g_dst_pos           = 0;
  g_out_segment_count = 0;
  g_unpack_error      = false;

  if (!(g_compression == HERAD_COMP_HSQ ? hsq_unpack() : sqx_unpack())) return false;

  g_song_segments = g_out_segments;
  g_file_size     = g_dst_pos;

  return true;
}

/* ------------------------------------------------------------------------
 * Version detection
 * --------------------------------------------------------------------- */

static bool valid_param(uint16_t *const pos)
{
  return song_byte((*pos)++) <= 0x7F;
}

static bool valid_event(uint16_t *const pos, const uint16_t end, const bool v2)
{
  uint8_t status;

  while (*pos < end && (song_byte((*pos)++) & 0x80))
    ;
  if (*pos >= end) return false;

  status = song_byte((*pos)++);

  if (status < 0x80) return false;
  if (status < 0x90 && v2) return valid_param(pos);
  if (status < 0xC0) return valid_param(pos) && valid_param(pos);
  if (status < 0xF0) return valid_param(pos);
  if (status == 0xFF) *pos = end;

  return true;
}

/* True when the version 1 parser is the first one to fail: version 2 file */
static bool detect_v2(void)
{
  uint8_t  i;
  uint16_t v1_pos, v2_pos, end;

  for (i = 0; i < g_number_of_tracks; i++)
  {
    v1_pos = v2_pos = g_track[i].start;
    end             = g_track[i].end;

    while (v1_pos < end || v2_pos < end)
    {
      if (v1_pos < end && !valid_event(&v1_pos, end, false)) return true;
      if (v2_pos < end && !valid_event(&v2_pos, end, true)) return false;
    }
  }

  return false;
}

/* ------------------------------------------------------------------------
 * OPL
 * --------------------------------------------------------------------- */

static void write_opl(const uint8_t c, const uint8_t reg, const uint8_t value)
{
  if (c < HERAD_NUM_VOICES)
    OPL_1_WRITE(reg, value);
  else
    OPL_2_WRITE(reg, value);
}

static uint8_t voice_of(const uint8_t c)
{
  return (c < HERAD_NUM_VOICES) ? c : c - HERAD_NUM_VOICES;
}

/* Key off, mute and clear both operators of one voice */
static void reset_voice(const uint8_t c)
{
  uint8_t voice = voice_of(c);
  uint8_t slot  = g_slot_offset[voice];
  uint8_t op;

  for (op = 0; op < 2; op++, slot += 3)
  {
    write_opl(c, OPL_REG_KSL_LEVEL + slot, 0x3F);       /* minimum level */
    write_opl(c, OPL_REG_SUSTAIN_RELEASE + slot, 0xFF); /* fastest release */
    write_opl(c, OPL_REG_AM_VIB + slot, 0x00);
    write_opl(c, OPL_REG_ATTACK_DECAY + slot, 0x00);
    write_opl(c, OPL_REG_WAVE_SELECT + slot, 0x00);
  }
  write_opl(c, OPL_REG_KEYON_BLOCK + voice, 0x00);
  write_opl(c, OPL_REG_FEEDBACK_CONNECTION + voice, 0x00);
}

static void write_connection(const uint8_t c, const uint8_t feedback)
{
  const HERAD_INSTRUMENT *inst  = &g_voice_inst[c];
  uint8_t                 value = (inst->con ? 0 : 1) | ((feedback & 7) << 1);

  if (g_agd) value |= ((inst->pan == 0 || inst->pan > 3) ? 3 : inst->pan) << 4;

  write_opl(c, OPL_REG_FEEDBACK_CONNECTION + voice_of(c), value);
}

static void change_program(const uint8_t c)
{
  const HERAD_INSTRUMENT *inst = &g_voice_inst[c];
  uint8_t                 slot, wave_mask;

  slot      = g_slot_offset[voice_of(c)];
  wave_mask = g_agd ? 7 : 3;

  write_opl(c, OPL_REG_AM_VIB + slot,
            (inst->mod_mul & 15) | ((inst->mod_ksr & 1) << 4) | (inst->mod_eg ? 0x20 : 0) |
                ((inst->mod_vib & 1) << 6) | ((inst->mod_am & 1) << 7));
  write_opl(c, OPL_REG_AM_VIB + OPL_CARRIER_OFFSET + slot,
            (inst->car_mul & 15) | ((inst->car_ksr & 1) << 4) | (inst->car_eg ? 0x20 : 0) |
                ((inst->car_vib & 1) << 6) | ((inst->car_am & 1) << 7));

  write_opl(c, OPL_REG_KSL_LEVEL + slot, (inst->mod_out & 63) | ((inst->mod_ksl & 3) << 6));
  write_opl(c, OPL_REG_KSL_LEVEL + OPL_CARRIER_OFFSET + slot,
            (inst->car_out & 63) | ((inst->car_ksl & 3) << 6));

  write_opl(c, OPL_REG_ATTACK_DECAY + slot, (inst->mod_D & 15) | ((inst->mod_A & 15) << 4));
  write_opl(c, OPL_REG_ATTACK_DECAY + OPL_CARRIER_OFFSET + slot,
            (inst->car_D & 15) | ((inst->car_A & 15) << 4));

  write_opl(c, OPL_REG_SUSTAIN_RELEASE + slot, (inst->mod_R & 15) | ((inst->mod_S & 15) << 4));
  write_opl(c, OPL_REG_SUSTAIN_RELEASE + OPL_CARRIER_OFFSET + slot,
            (inst->car_R & 15) | ((inst->car_S & 15) << 4));

  write_connection(c, inst->feedback);

  write_opl(c, OPL_REG_WAVE_SELECT + slot, inst->mod_wave & wave_mask);
  write_opl(c, OPL_REG_WAVE_SELECT + OPL_CARRIER_OFFSET + slot, inst->car_wave & wave_mask);
}

static void load_instrument(const uint8_t c, const uint8_t index)
{
  select_segment(g_inst_segment);
  memcpy(&g_voice_inst[c], (void *) (SONG_BASE_ADDRESS + (uint16_t) index * HERAD_INST_SIZE),
         HERAD_INST_SIZE);
}

/* Version 2 keymap instrument? Leaves g_inst_segment selected */
static bool is_keymap(const uint8_t index)
{
  select_segment(g_inst_segment);

  return g_v2 && *(const int8_t *) (SONG_BASE_ADDRESS + (uint16_t) index * HERAD_INST_SIZE) == -1;
}

/* ------------------------------------------------------------------------
 * Instrument macros
 * --------------------------------------------------------------------- */

static uint8_t scale_level(const int8_t sens, const uint8_t level, const int8_t range,
                           const uint8_t max)
{
  uint8_t value;

  if (sens < 0)
    value = level >> (uint8_t) (sens + range);
  else
    value = (uint8_t) (0x80 - level) >> (uint8_t) (range - sens);

  return (value > max) ? max : value;
}

static void macro_output(const uint8_t c, const int8_t sens, const uint8_t level, const uint8_t reg,
                         const uint8_t out, const uint8_t ksl)
{
  uint16_t output;

  if (sens < -4 || sens > 4) return;

  output = (uint16_t) scale_level(sens, level, 4, 63) + out;
  if (output > 63) output = 63;

  write_opl(c, reg + g_slot_offset[voice_of(c)], output | ((ksl & 3) << 6));
}

static void macro_mod_output(const uint8_t c, const int8_t sens, const uint8_t level)
{
  macro_output(c, sens, level, OPL_REG_KSL_LEVEL, g_voice_inst[c].mod_out, g_voice_inst[c].mod_ksl);
}

static void macro_car_output(const uint8_t c, const int8_t sens, const uint8_t level)
{
  macro_output(c, sens, level, OPL_REG_KSL_LEVEL + OPL_CARRIER_OFFSET, g_voice_inst[c].car_out,
               g_voice_inst[c].car_ksl);
}

static void macro_feedback(const uint8_t c, const int8_t sens, const uint8_t level)
{
  uint8_t feedback;

  if (sens < -6 || sens > 6) return;

  feedback = scale_level(sens, level, 7, 7) + g_voice_inst[c].feedback;
  if (feedback > 7) feedback = 7;

  write_connection(c, feedback);
}

/* ------------------------------------------------------------------------
 * Notes
 * --------------------------------------------------------------------- */

static void set_frequency(const uint8_t c, const uint8_t oct, const uint16_t freq, const bool on)
{
  uint8_t voice = voice_of(c);

  write_opl(c, OPL_REG_FNUM_LOW + voice, freq & 0xFF);
  write_opl(c, OPL_REG_KEYON_BLOCK + voice, ((freq >> 8) & 3) | ((oct & 7) << 2) | (on ? 0x20 : 0));
}

static void play_note(const uint8_t c, uint8_t note, const uint8_t state)
{
  const HERAD_INSTRUMENT *inst = &g_voice_inst[c];
  HERAD_CHANNEL          *chn  = &g_channel[c];
  uint8_t                 bend, amount, step, fraction;
  int8_t                  oct, key;
  int16_t                 detune;

  if (inst->mc_transpose)
  {
    uint8_t diff = inst->mc_transpose - 0x31;

    if (g_v2 && diff < 0x60)
      note = diff + 0x18;
    else
      note += inst->mc_transpose;
  }

  note -= 24;
  if (state != HERAD_NOTE_UPDATE && note >= 0x60) note = 0;

  oct = note / HERAD_NUM_NOTES;
  key = note % HERAD_NUM_NOTES;

  if (state != HERAD_NOTE_UPDATE && inst->mc_slide_dur)
    chn->slide_dur = (state == HERAD_NOTE_ON) ? inst->mc_slide_dur : 0;

  bend = chn->bend;

  if (bend < HERAD_BEND_CENTER)
  {
    amount = HERAD_BEND_CENTER - bend;
    step   = (inst->mc_slide_coarse & 1) ? amount / 5 : amount >> 5;

    key -= step;
    if (key < 0)
    {
      key += HERAD_NUM_NOTES;
      oct--;
    }
    if (oct < 0)
    {
      key = 0;
      oct = 0;
    }
  }
  else
  {
    amount = bend - HERAD_BEND_CENTER;
    step   = (inst->mc_slide_coarse & 1) ? amount / 5 : amount >> 5;

    key += step;
    if (key >= HERAD_NUM_NOTES)
    {
      key -= HERAD_NUM_NOTES;
      oct++;
    }
    if (key >= HERAD_NUM_NOTES) key = HERAD_NUM_NOTES - 1; /* out of range in the original */
  }

  if (inst->mc_slide_coarse & 1)
  {
    detune = g_coarse_bend[(amount % 5) + (key >= 6 ? 5 : 0)];
  }
  else
  {
    fraction = amount << 3;
    step     = (bend < HERAD_BEND_CENTER) ? g_fine_bend[key] : g_fine_bend[key + 1];
    detune   = ((uint16_t) step * fraction) >> 8;
  }

  if (bend < HERAD_BEND_CENTER) detune = -detune;

  set_frequency(c, oct, g_fnum[key] + detune, state != HERAD_NOTE_OFF);
}

/* ------------------------------------------------------------------------
 * Events
 * --------------------------------------------------------------------- */

static void ev_note_on(const uint8_t c, const uint8_t note, const uint8_t velocity)
{
  HERAD_CHANNEL          *chn  = &g_channel[c];
  const HERAD_INSTRUMENT *inst = &g_voice_inst[c];

  if (chn->keyon)
  {
    chn->keyon = false;
    play_note(c, chn->note, HERAD_NOTE_OFF);
  }

  if (is_keymap(chn->program))
  {
    /* Keymap layout: mode, voice, start note, dummy, 36 instruments.
       is_keymap() has selected the instrument segment. */
    const uint8_t *map =
        (const uint8_t *) (SONG_BASE_ADDRESS + (uint16_t) chn->program * HERAD_INST_SIZE);
    int8_t  mp = note - (uint8_t) (map[2] + 24);
    uint8_t index;

    if (mp < 0 || mp >= HERAD_INST_SIZE - 4) return;

    /* The keymap's own number repeats the preceding drum */
    index = map[4 + mp];
    while (index == chn->program && mp > 0)
      index = map[4 + --mp];

    if (index >= g_number_of_insts || is_keymap(index)) return;

    load_instrument(c, index);
    change_program(c);
  }

  chn->note  = note;
  chn->keyon = true;
  chn->bend  = HERAD_BEND_CENTER;

  play_note(c, note, HERAD_NOTE_ON);

  if (inst->mc_mod_out_vel) macro_mod_output(c, inst->mc_mod_out_vel, velocity);
  if (inst->mc_car_out_vel) macro_car_output(c, inst->mc_car_out_vel, velocity);
  if (inst->mc_fb_vel) macro_feedback(c, inst->mc_fb_vel, velocity);
}

static void ev_note_off(const uint8_t c, const uint8_t note)
{
  if (note != g_channel[c].note || !g_channel[c].keyon) return;

  g_channel[c].keyon = false;
  play_note(c, note, HERAD_NOTE_OFF);
}

static void ev_program_change(const uint8_t c, const uint8_t program)
{
  if (program >= g_number_of_insts) return;

  g_channel[c].program = program;

  /* A keymap is not an instrument: it is resolved at note on */
  if (is_keymap(program)) return;

  load_instrument(c, program);
  change_program(c);
}

static void ev_aftertouch(const uint8_t c, const uint8_t velocity)
{
  const HERAD_INSTRUMENT *inst = &g_voice_inst[c];

  if (g_v2) return;

  if (inst->mc_mod_out_at) macro_mod_output(c, inst->mc_mod_out_at, velocity);
  /* The check on mc_car_out_vel is also in the original */
  if (inst->mc_car_out_at && inst->mc_car_out_vel)
    macro_car_output(c, inst->mc_car_out_at, velocity);
  if (inst->mc_fb_at) macro_feedback(c, inst->mc_fb_at, velocity);
}

static void ev_pitch_bend(const uint8_t c, const uint8_t bend)
{
  g_channel[c].bend = bend;
  if (g_channel[c].keyon) play_note(c, g_channel[c].note, HERAD_NOTE_UPDATE);
}

static uint16_t get_delta(HERAD_TRACK *const track)
{
  uint16_t result = 0;
  uint8_t  value;

  do
  {
    value  = song_byte(track->pos++);
    result = (result << 7) | (value & 0x7F);
  } while ((value & 0x80) && track->pos < track->end);

  return result;
}

static void execute_command(const uint8_t c, HERAD_TRACK *const track)
{
  uint8_t status = song_byte(track->pos++);
  uint8_t par_1, par_2 = 0;

  if (status < 0x80 || status >= 0xF0)
  {
    track->pos = track->end;
    return;
  }

  status &= 0xF0;
  par_1 = song_byte(track->pos++);
  if (status == 0x90 || status == 0xA0 || status == 0xB0 || (status == 0x80 && !g_v2))
    par_2 = song_byte(track->pos++);

  switch (status)
  {
  case 0x80:
    ev_note_off(c, par_1);
    break;
  case 0x90:
    ev_note_on(c, par_1, par_2 & 0x7F);
    break;
  case 0xC0:
    ev_program_change(c, par_1);
    break;
  case 0xD0:
    ev_aftertouch(c, par_1 & 0x7F);
    break;
  case 0xE0:
    ev_pitch_bend(c, par_1);
    break;
  }
}

static void process_events(void)
{
  uint8_t        i;
  HERAD_TRACK   *track = g_track;
  HERAD_CHANNEL *chn   = g_channel;

  g_song_end = true;

  for (i = 0; i < g_number_of_tracks; i++, track++, chn++)
  {
    if (chn->slide_dur && chn->keyon)
    {
      chn->slide_dur--;
      chn->bend += g_voice_inst[i].mc_slide_range;
      if (chn->note & 0x7F) play_note(i, chn->note, HERAD_NOTE_UPDATE);
    }

    if (track->pos >= track->end) continue;
    g_song_end = false;

    if (!track->counter)
    {
      bool first = (track->pos == track->start);

      track->ticks = get_delta(track);
      if (first && track->ticks) track->ticks++; /* there is 1 excess tick at the start */
    }

    if (++track->counter >= track->ticks)
    {
      track->counter = 0;
      while (track->pos < track->end)
      {
        execute_command(i, track);

        if (track->pos >= track->end || song_byte(track->pos)) break;
        track->pos++; /* next delay is zero */
      }
    }
    else if (track->ticks >= 0x8000)
    {
      track->pos = track->end;
    }
  }
}