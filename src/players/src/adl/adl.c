/*
 * ADL: Westwood ADL (AdLib) player implementation for RoboPlay
 */

#include <string.h>
#include <stdint.h>

#include "opl.h"
#include "player_interface.h"
#include "adl.h"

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
  return "Westwood ADL Player v1.0 by RoboSoft";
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
 * Get additional description of currently loaded song
 * ========================================================= */
const char *get_song_description(void)
{
  return g_description;
}

/* =========================================================
 * Player interface: get_subsongs
 *
 * Returns the number of subsongs in the currently loaded file.
 * ========================================================= */
uint8_t get_subsongs(void)
{
  return (uint8_t) g_num_subsongs;
}

/* =========================================================
 * Player interface: get_refresh_rate
 *
 * Returns the playback refresh rate required by this player in Hz.
 * ========================================================= */
float get_refresh_rate(void)
{
  return (float) ADL_CALLBACKS_PER_SEC;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified ADL file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char *const file_name)
{
  uint16_t i;

  g_segment_valid   = false;
  g_song_end        = false;
  g_song_playing    = false;
  g_num_subsongs    = 0;
  g_cur_subsong     = 0;
  g_version         = 0;
  g_num_programs    = 0;
  g_data_start      = 0;
  g_sound_data_size = 0;

  if (!read_file(file_name)) return false;

  if (g_file_size < ADL_MIN_SIZE) return false;

  /* ------------------------------------------------------------------
   * Version / track-entry detection
   *
   * Layout:
   *   v1:     120 byte track table, 150 prog + 150 inst words  @720
   *   v2/v3:  120 byte track table, 250 prog + 250 inst words  @1120
   *   v4:     250 word track table, 500 prog + 500 inst words  @2500
   * ------------------------------------------------------------------ */
  {
    uint16_t w;
    int      track_table_size;
    int      sound_data_ofs;
    int      num_progs;
    int      j;

    /* Read up to 500 bytes of track entries into g_track_entries */
    for (i = 0; i < 500 && i < g_file_size; i++)
      g_track_entries[i] = peek(g_song_segments, i);

    /* Detect v4 vs v1/2/3: v4 track entries are words < 500 or 0xFFFF */
    g_version        = ADL_VERSION_4;
    track_table_size = 500;
    for (i = 0; i < 500; i += 2)
    {
      w = (uint16_t) g_track_entries[i] | ((uint16_t) g_track_entries[i + 1] << 8);
      if (w >= 500 && w < 0xFFFF)
      {
        g_version        = ADL_VERSION_3; /* 1, 2 or 3 – refined below */
        track_table_size = 120;
        break;
      }
    }

    sound_data_ofs = track_table_size;
    if ((uint32_t) sound_data_ofs >= g_file_size) return false;

    /* The sound data follows the track table */
    g_data_start      = (uint16_t) sound_data_ofs;
    g_sound_data_size = (uint16_t) (g_file_size - (uint32_t) sound_data_ofs);

    if (g_version < 4)
    {
      /* Distinguish v1 (150 programs, min offset 600) from v2/v3 (250, min 1000) */
      num_progs = 150;
      g_version = ADL_VERSION_2; /* assume v2/v3, may drop to v1 */
      for (j = 0; j < num_progs * 2; j += 2)
      {
        if ((uint16_t) j + 1 >= g_sound_data_size) break;
        w = data_word((uint16_t) j);
        if (w > 0 && w < 600) return false; /* bad data */
        if (w > 0 && w < 1000) g_version = ADL_VERSION_1;
      }

      if (g_version > 1)
      {
        if (g_file_size < 1120) return false;
        num_progs = 250;
        for (j = 150 * 2; j < num_progs * 2; j += 2)
        {
          if ((uint16_t) j + 1 >= g_sound_data_size) break;
          w = data_word((uint16_t) j);
          if (w > 0 && w < 1000) return false;
        }
        /* v2 vs v3 cannot be told apart from the header alone; default to 3 */
        if (g_version == ADL_VERSION_2) g_version = ADL_VERSION_3;
      }
      g_num_programs = num_progs;
    }
    else
    {
      if (g_file_size < 2500) return false;
      num_progs = 500;
      for (j = 0; j < num_progs * 2; j += 2)
      {
        if ((uint16_t) j + 1 >= g_sound_data_size) break;
        w = data_word((uint16_t) j);
        if (w > 0 && w < 2000) return false;
      }
      g_num_programs = num_progs;
    }

    /* Count subsongs */
    if (g_version == 4)
    {
      g_num_subsongs = 0;
      for (i = 250; i > 0; i--)
      {
        w = (uint16_t) g_track_entries[(i - 1) * 2] |
            ((uint16_t) g_track_entries[(i - 1) * 2 + 1] << 8);
        if (w < (uint16_t) g_num_programs)
        {
          g_num_subsongs = i;
          break;
        }
      }
    }
    else
    {
      g_num_subsongs = 0;
      for (i = 120; i > 0; i--)
      {
        if (g_track_entries[i - 1] < g_num_programs)
        {
          g_num_subsongs = i;
          break;
        }
      }
    }
    if (g_num_subsongs == 0) g_num_subsongs = 1;
  }

  build_subsong_map();
  g_cur_subsong = g_default_index; /* rewind(0) starts with this one */
  build_description();

  g_player_interface->use_audio_type(AUDIO_TYPE_OPL2);
  return true;
}

/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(const uint8_t subsong)
{
  if (subsong >= g_num_subsongs) return;

  /* subsong 0 of the player is the default one */
  g_cur_subsong = (subsong + g_default_index) % g_num_subsongs;
  build_description();

  g_segment_valid = false;

  /* Silence everything */
  stop_all_channels();

  /* Reset driver state */
  g_program_queue_start       = 0;
  g_program_queue_end         = 0;
  g_program_start_timeout     = 0;
  g_retry_sounds              = false;
  g_callback_timer            = 0xFF;
  g_tempo                     = 0;
  g_beat_divider              = 0;
  g_beat_div_cnt              = 0;
  g_beat_counter              = 0;
  g_beat_waiting              = 0;
  g_rhythm_section_bits       = 0;
  g_vibrato_and_am_depth_bits = 0;
  g_music_volume              = 0xFF;
  g_sfx_volume                = 0xFF;
  g_rnd                       = 0x1234;
  g_sync_jump_mask            = 0;
  g_song_end                  = false;

  /* Rhythm levels must not carry over from the previous subsong */
  g_op_level_bd = g_op_level_hh = g_op_level_sd = g_op_level_tt = g_op_level_cy = 0;
  g_op_extra_level1_bd = g_op_extra_level1_hh = g_op_extra_level1_sd = 0;
  g_op_extra_level1_tt = g_op_extra_level1_cy = 0;
  g_op_extra_level2_bd = g_op_extra_level2_hh = g_op_extra_level2_sd = 0;
  g_op_extra_level2_tt = g_op_extra_level2_cy = 0;
  g_song_playing                              = true;

  memset(g_channels, 0, sizeof(g_channels));
  reset_adlib_state(); /* after the memset: it initialises the channels */
  memset(g_program_queue, 0, sizeof(g_program_queue));

  /* Resolve track entry → program ID and start it */
  {
    uint16_t sound_id = get_track_entry(g_subsong_map[g_cur_subsong]);

    if (sound_id != (g_version == 4 ? 0xFFFF : 0xFF) && sound_id < g_num_programs)
      start_sound((int) sound_id, 0xFF);
  }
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
  if (!g_song_playing) return false;

  g_segment_valid = false; /* others may have remapped the window */

  callback();

  /* If no channel has a dataptr we consider the song finished. */
  {
    int  c;
    bool any = false;
    for (c = 0; c < ADL_MAX_CHANNELS; c++)
    {
      if (g_channels[c].dataptr)
      {
        any = true;
        break;
      }
    }
    if (!any && g_program_queue_start == g_program_queue_end) g_song_end = true;
  }

  return !g_song_end;
}

/* =========================================================
 * Support functions
 * ========================================================= */

static uint16_t get_track_entry(const uint16_t subsong)
{
  if (g_version == 4)
    return (uint16_t) g_track_entries[subsong * 2] |
           ((uint16_t) g_track_entries[subsong * 2 + 1] << 8);
  return g_track_entries[subsong];
}

/* number of bytes from a program to the next one in the file */
static uint16_t program_length(const uint16_t start)
{
  int      p;
  uint16_t offset;
  uint16_t end = g_sound_data_size;

  for (p = 0; p < g_num_programs; p++)
  {
    offset = data_word((uint16_t) p << 1);
    if (offset > start && offset < end) end = offset;
  }
  return end - start;
}

/* Music is started by a control program (channel 9) with a priority below
   that of stop / fade-out. Jingles look the same, but the programs they
   start are small. */
static bool is_music(uint16_t program)
{
  uint16_t pos, end, child;
  uint16_t total = 0;

  if (data_byte(program) != 9 || data_byte(program + 1) >= ADL_STOP_PRIORITY) return false;

  pos = program + 2;
  end = pos + program_length(program) - 2;

  for (; pos + 1 < end; pos++)
  {
    if (data_byte(pos) != 0x82) continue; /* opcode: start program */
    child = get_program(data_byte(++pos));
    if (child) total += program_length(child);
    if (total >= ADL_MUSIC_MIN_SIZE) return true;
  }
  return false;
}

static void add_playable(const int first)
{
  int      i;
  uint16_t id, program;

  for (i = first; i < g_num_subsongs && g_playable_count < sizeof(g_subsong_map); i++)
  {
    id = get_track_entry(i);
    /* empty entries (0xFF / 0xFFFF) are >= g_num_programs */
    if (id >= g_num_programs) continue;
    program = get_program(id);
    if (!has_bytes(program, 2) || data_byte(program) > 9) continue;
    /* skip stop / fade-out tracks */
    if (data_byte(program) == 9 && data_byte(program + 1) >= ADL_STOP_PRIORITY) continue;
    g_subsong_map[g_playable_count++] = (uint8_t) i;
  }
}

/* Reduce the subsong list to the entries that can be played and pick the
   default: the first music track, or else the first entry */
static void build_subsong_map(void)
{
  uint8_t i;

  g_playable_count = 0;
  g_default_index  = 0;
  g_subsong_map[0] = 0;

  add_playable(2);
  if (!g_playable_count) add_playable(0);

  for (i = 0; i < g_playable_count; i++)
    if (is_music(get_program(get_track_entry(g_subsong_map[i]))))
    {
      g_default_index = i;
      break;
    }

  g_num_subsongs = g_playable_count ? g_playable_count : 1;
}

static char *append_text(char *dest, const char *text)
{
  while (*text)
    *dest++ = *text++;
  return dest;
}

static char *append_number(char *dest, uint8_t value)
{
  if (value >= 100) *dest++ = '0' + value / 100;
  if (value >= 10) *dest++ = '0' + (value / 10) % 10;
  *dest++ = '0' + value % 10;
  return dest;
}

static void build_description(void)
{
  char *p = g_description;

  p  = append_text(p, "Westwood ADL v");
  p  = append_number(p, g_version);
  p  = append_text(p, ", subsong ");
  p  = append_number(p, (uint8_t) (g_cur_subsong + 1));
  p  = append_text(p, "/");
  p  = append_number(p, (uint8_t) g_num_subsongs);
  *p = '\0';
}

/* =========================================================
 * File / memory helpers
 * ========================================================= */

static void select_segment(const uint8_t segment)
{
  if (!g_segment_valid || segment != g_current_segment)
  {
    g_player_interface->memory_activate_segment(segment);
    g_current_segment = segment;
    g_segment_valid   = true;
  }
}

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

static uint8_t data_byte(uint16_t pos)
{
  return peek(g_song_segments, g_data_start + pos);
}

static uint16_t data_word(uint16_t pos)
{
  return peek_word(g_song_segments, g_data_start + pos);
}

/* true if pos is valid and count bytes can be read from it */
static bool has_bytes(uint16_t pos, uint8_t count)
{
  return pos && pos <= g_sound_data_size && count <= g_sound_data_size - pos;
}

/* relative jump; returns 0 if the target is outside the sound data */
static uint16_t offset_by(uint16_t pos, int16_t add)
{
  if (add < 0)
  {
    uint16_t back = (uint16_t) 0 - (uint16_t) add;
    return (back > pos) ? 0 : pos - back;
  }
  return ((uint16_t) add > g_sound_data_size - pos) ? 0 : pos + (uint16_t) add;
}

static bool read_file(const char *const file_name)
{
  uint16_t offset = 0;
  uint16_t bytes_read;
  uint8_t  index = 0;

  g_raw_segments[0] = g_player_interface->memory_get_initial_segment();
  g_file_size       = 0;
  g_song_segments   = g_raw_segments;

  g_player_interface->file_open(file_name);
  select_segment(g_raw_segments[0]);

  for (;;)
  {
    bytes_read = g_player_interface->file_read_to_segment(offset, SONG_DATA_SIZE - offset);
    if (!bytes_read) break;

    g_file_size += bytes_read;
    if (g_file_size > ADL_MAX_SIZE) break;

    offset += bytes_read;
    if (offset == SONG_DATA_SIZE)
    {
      if (index + 1 >= (uint8_t) (sizeof(g_raw_segments) / sizeof(g_raw_segments[0]))) break;
      g_raw_segments[++index] = g_player_interface->memory_allocate_segment();
      select_segment(g_raw_segments[index]);
      offset = 0;
    }
  }

  g_player_interface->file_close();

  return g_file_size >= ADL_MIN_SIZE && g_file_size <= ADL_MAX_SIZE;
}

/* =========================================================
 * OPL helpers
 * ========================================================= */

static void write_opl(const uint8_t reg, const uint8_t value)
{
  OPL_1_WRITE(reg, value);
}

static void init_channel(ADL_CHANNEL *channel);

static void reset_adlib_state(void)
{
  uint8_t i;

  write_opl(0x01, 0x20); /* enable waveform select */
  write_opl(0x08, 0x00);
  write_opl(0xBD, 0x00);

  init_channel(&g_channels[9]);
  for (i = 0; i < ADL_NUM_VOICES; i++)
  {
    write_opl(0x40 + g_reg_offset[i], 0x3F);
    write_opl(0x43 + g_reg_offset[i], 0x3F);
    init_channel(&g_channels[i]);
  }
}

/* =========================================================
 * Channel helpers (stubs)
 * ========================================================= */

static void init_channel(ADL_CHANNEL *channel)
{
  uint8_t level2 = channel->opExtraLevel2;

  memset(channel, 0, sizeof(*channel));
  channel->opExtraLevel2 = level2;
  channel->spacing1      = 1;
  channel->tempo         = 0xFF;
  channel->timer         = 0xFF;
  channel->duration      = 1;
}

static void note_off(ADL_CHANNEL *channel)
{
  if (g_cur_channel >= ADL_NUM_VOICES) return;
  /* Rhythm mode owns channels 6-8 */
  if (g_rhythm_section_bits && g_cur_channel >= 6) return;

  channel->regBx &= 0xDF;
  write_opl(0xB0 + g_cur_channel, channel->regBx);
}

static void init_adlib_channel(const uint8_t num)
{
  uint8_t offset;

  if (num >= ADL_NUM_VOICES) return;
  if (g_rhythm_section_bits && num >= 6) return;

  offset = g_reg_offset[num];
  write_opl(0x60 + offset, 0xFF);
  write_opl(0x63 + offset, 0xFF);
  write_opl(0x80 + offset, 0xFF);
  write_opl(0x83 + offset, 0xFF);
  write_opl(0xB0 + num, 0x00);
  write_opl(0xB0 + num, 0x20); /* key-on with zeroed octave (original behaviour) */
}

/* =========================================================
 * Program lookup
 * ========================================================= */

static uint16_t get_program(const int prog_id)
{
  uint16_t offset;

  if (prog_id < 0 || (uint16_t) prog_id >= (g_sound_data_size >> 1)) return 0;

  offset = data_word((uint16_t) prog_id << 1);
  return (offset < g_sound_data_size) ? offset : 0;
}

static uint16_t get_instrument(const int instrument_id)
{
  return get_program(g_num_programs + instrument_id);
}

/* =========================================================
 * Sound start / stop
 * ========================================================= */

static void start_sound(const int track, const int volume)
{
  uint16_t track_data = get_program(track);
  if (!track_data) return;

  /* Simple queue: single entry for the skeleton */
  g_program_queue[0].data   = track_data;
  g_program_queue[0].id     = (uint8_t) track;
  g_program_queue[0].volume = (uint8_t) volume;
  g_program_queue_start     = 0;
  g_program_queue_end       = 1;
  g_program_start_timeout   = 0;
}

static void stop_all_channels(void)
{
  int c;

  for (c = 0; c < ADL_MAX_CHANNELS; c++)
  {
    g_cur_channel          = (uint8_t) c;
    g_channels[c].priority = 0;
    g_channels[c].dataptr  = 0;
    if (c < ADL_NUM_VOICES) note_off(&g_channels[c]);
  }

  g_program_queue_start   = 0;
  g_program_queue_end     = 0;
  g_program_queue[0].data = 0;
  g_program_start_timeout = 0;
  g_retry_sounds          = false;
}

/* =========================================================
 * Utility
 * ========================================================= */

static bool advance_timer(uint8_t *timer, uint8_t tempo)
{
  uint8_t old = *timer;
  *timer += tempo;
  return *timer < old;
}

static uint16_t get_random_nr(void)
{
  g_rnd += 0x9248;
  {
    uint16_t low = g_rnd & 7;
    g_rnd >>= 3;
    g_rnd |= (low << 13);
  }
  return g_rnd;
}

static uint8_t clip_u8(int value, int min, int max)
{
  if (value < min) return (uint8_t) min;
  if (value > max) return (uint8_t) max;
  return (uint8_t) value;
}

/* =========================================================
 * Volume helpers
 * ========================================================= */

static uint8_t calculate_op_level1(ADL_CHANNEL *ch)
{
  uint8_t  value = ch->opLevel1 & 0x3F; /* 8 bit: must wrap like the original */
  uint16_t level3;

  if (ch->twoChan)
  {
    value += ch->opExtraLevel1;
    value += ch->opExtraLevel2;

    level3 = (uint16_t) (ch->opExtraLevel3 ^ 0x3F) * ch->volumeModifier;
    if (level3) level3 = (level3 + 0x3F) >> 8;
    value += (uint8_t) level3 ^ 0x3F;
  }

  if (value > 0x3F) value = 0x3F;
  if (!ch->volumeModifier) value = 0x3F;
  return value | (ch->opLevel1 & 0xC0);
}

static uint8_t calculate_op_level2(ADL_CHANNEL *ch)
{
  uint8_t  value = ch->opLevel2 & 0x3F; /* 8 bit: must wrap like the original */
  uint16_t level3;

  value += ch->opExtraLevel1;
  value += ch->opExtraLevel2;

  level3 = (uint16_t) (ch->opExtraLevel3 ^ 0x3F) * ch->volumeModifier;
  if (level3) level3 = (level3 + 0x3F) >> 8;
  value += (uint8_t) level3 ^ 0x3F;

  if (value > 0x3F) value = 0x3F;
  if (!ch->volumeModifier) value = 0x3F;
  return value | (ch->opLevel2 & 0xC0);
}

static void adjust_volume(ADL_CHANNEL *ch)
{
  if (g_cur_channel >= ADL_NUM_VOICES) return;
  write_opl(0x43 + g_reg_offset[g_cur_channel], calculate_op_level2(ch));
  if (ch->twoChan) write_opl(0x40 + g_reg_offset[g_cur_channel], calculate_op_level1(ch));
}

/* =========================================================
 * Note / instrument helpers
 * ========================================================= */

static void setup_duration(uint8_t duration, ADL_CHANNEL *ch)
{
  if (ch->durationRandomness)
  {
    ch->duration = duration + (get_random_nr() & ch->durationRandomness);
    return;
  }
  if (ch->fractionalSpacing) ch->spacing2 = (duration >> 3) * ch->fractionalSpacing;
  ch->duration = duration;
}

static void setup_note(uint8_t raw_note, ADL_CHANNEL *ch, bool force_bend)
{
  int8_t   note, octave;
  uint16_t freq;

  if (g_cur_channel >= ADL_NUM_VOICES) return;

  ch->rawNote = raw_note;
  note        = (raw_note & 0x0F) + ch->baseNote;
  octave      = ((raw_note + ch->baseOctave) >> 4) & 0x0F;

  if (note >= 12)
  {
    octave += note / 12;
    note %= 12;
  }
  else if (note < 0)
  {
    int8_t octs = -(note + 1) / 12 + 1;
    octave -= octs;
    note += 12 * octs;
  }

  freq = g_freq_table[note] + ch->baseFreq;

  if (ch->pitchBend || force_bend)
  {
    uint8_t        index_note = clip_u8(raw_note & 0x0F, 0, 11);
    uint8_t        bend_abs;
    const uint8_t *table;

    if (ch->pitchBend >= 0)
    {
      bend_abs = (uint8_t) clip_u8(ch->pitchBend, 0, 31);
      table    = g_pitch_bend_tables[index_note + 2];
      freq += table[bend_abs];
    }
    else
    {
      bend_abs = (uint8_t) clip_u8(-ch->pitchBend, 0, 31);
      table    = g_pitch_bend_tables[index_note];
      freq -= table[bend_abs];
    }
  }

  octave    = clip_u8(octave, 0, 7) << 2;
  ch->regAx = freq & 0xFF;
  ch->regBx = (ch->regBx & 0x20) | (uint8_t) octave | ((freq >> 8) & 0x03);

  write_opl(0xA0 + g_cur_channel, ch->regAx);
  write_opl(0xB0 + g_cur_channel, ch->regBx);
}

static void setup_instrument(uint8_t reg_offset, uint16_t pos, ADL_CHANNEL *ch)
{
  uint8_t        temp, i;
  uint8_t        data[11];
  const uint8_t *dataptr = data;

  if (g_cur_channel >= ADL_NUM_VOICES) return;
  if (!has_bytes(pos, 11)) return;
  for (i = 0; i < 11; i++)
    data[i] = data_byte(pos + i);

  write_opl(0x20 + reg_offset, *dataptr++);
  write_opl(0x23 + reg_offset, *dataptr++);

  temp = *dataptr++;
  write_opl(0xC0 + g_cur_channel, temp);
  ch->twoChan = temp & 1;

  write_opl(0xE0 + reg_offset, *dataptr++);
  write_opl(0xE3 + reg_offset, *dataptr++);

  ch->opLevel1 = *dataptr++;
  ch->opLevel2 = *dataptr++;

  write_opl(0x40 + reg_offset, calculate_op_level1(ch));
  write_opl(0x43 + reg_offset, calculate_op_level2(ch));

  write_opl(0x60 + reg_offset, *dataptr++);
  write_opl(0x63 + reg_offset, *dataptr++);
  write_opl(0x80 + reg_offset, *dataptr++);
  write_opl(0x83 + reg_offset, *dataptr++);
}

static void note_on(ADL_CHANNEL *ch)
{
  if (g_cur_channel >= ADL_NUM_VOICES) return;
  ch->regBx |= 0x20;
  write_opl(0xB0 + g_cur_channel, ch->regBx);

  {
    int8_t   shift            = 9 - clip_u8(ch->vibratoStepRange, 0, 9);
    uint16_t freq             = ((ch->regBx << 8) | ch->regAx) & 0x3FF;
    ch->vibratoStep           = (freq >> shift) & 0xFF;
    ch->vibratoDelayCountdown = ch->vibratoDelay;
  }
}

/* =========================================================
 * Primary effects
 * ========================================================= */

static void primary_effect_slide(ADL_CHANNEL *ch)
{
  int16_t freq, step;
  uint8_t octave, key_on;

  if (g_cur_channel >= ADL_NUM_VOICES) return;
  if (!advance_timer(&ch->slideTimer, ch->slideTempo)) return;

  freq   = ((ch->regBx & 0x03) << 8) | ch->regAx;
  octave = ch->regBx & 0x1C;
  key_on = ch->regBx & 0x20;

  step = ch->slideStep;
  if (step > 0x3FF) step = 0x3FF;
  if (step < -0x3FF) step = -0x3FF;
  freq += step;

  if (ch->slideStep >= 0 && freq >= 734)
  {
    freq >>= 1;
    if (!(freq & 0x3FF)) ++freq;
    octave += 4;
  }
  else if (ch->slideStep < 0 && freq < 388)
  {
    if (freq < 0) freq = 0;
    freq <<= 1;
    if (!(freq & 0x3FF)) --freq;
    octave -= 4;
  }

  ch->regAx = freq & 0xFF;
  ch->regBx = key_on | (octave & 0x1C) | ((freq >> 8) & 0x03);
  write_opl(0xA0 + g_cur_channel, ch->regAx);
  write_opl(0xB0 + g_cur_channel, ch->regBx);
}

static void primary_effect_vibrato(ADL_CHANNEL *ch)
{
  if (g_cur_channel >= ADL_NUM_VOICES) return;
  if (ch->vibratoDelayCountdown)
  {
    ch->vibratoDelayCountdown--;
    return;
  }
  if (!advance_timer(&ch->vibratoTimer, ch->vibratoTempo)) return;

  if (ch->vibratoStepsCountdown == 1)
  {
    ch->vibratoStepsCountdown = ch->vibratoNumSteps;
    ch->vibratoStep           = -ch->vibratoStep;
  }
  else
    ch->vibratoStepsCountdown--;

  {
    int16_t freq = ((ch->regBx & 0x03) << 8) | ch->regAx;
    freq += ch->vibratoStep;
    ch->regAx = freq & 0xFF;
    ch->regBx = (ch->regBx & 0xFC) | ((freq >> 8) & 0x03);
    write_opl(0xA0 + g_cur_channel, ch->regAx);
    write_opl(0xB0 + g_cur_channel, ch->regBx);
  }
}

/* =========================================================
 * Opcode handlers
 * ========================================================= */

static int op_set_repeat(ADL_CHANNEL *ch, const uint8_t *v)
{
  ch->repeatCounter = v[0];
  return 0;
}

static int op_check_repeat(ADL_CHANNEL *ch, const uint8_t *v)
{
  if (--ch->repeatCounter)
  {
    int16_t  add    = (int16_t) ((uint16_t) v[0] | ((uint16_t) v[1] << 8));
    uint16_t target = offset_by(ch->dataptr, add);
    if (target) ch->dataptr = target;
  }
  return 0;
}

static int op_setup_program(ADL_CHANNEL *ch, const uint8_t *v)
{
  uint16_t     ptr, backup;
  uint8_t      chan, priority;
  ADL_CHANNEL *ch2;

  if (v[0] == 0xFF) return 0;
  ptr = get_program(v[0]);
  if (!has_bytes(ptr, 2)) return 0;

  chan     = data_byte(ptr++);
  priority = data_byte(ptr++);
  if (chan > 9) return 0;

  ch2 = &g_channels[chan];
  if (priority >= ch2->priority)
  {
    backup                  = ch->dataptr;
    g_program_start_timeout = 2;
    init_channel(ch2);
    ch2->priority       = priority;
    ch2->dataptr        = ptr;
    ch2->tempo          = 0xFF;
    ch2->timer          = 0xFF;
    ch2->duration       = 1;
    ch2->volumeModifier = (chan <= 5) ? g_music_volume : g_sfx_volume;
    init_adlib_channel(chan);
    ch->dataptr = backup;
  }
  return 0;
}

static int op_set_note_spacing(ADL_CHANNEL *ch, const uint8_t *v)
{
  ch->spacing1 = v[0];
  return 0;
}

static int op_jump(ADL_CHANNEL *ch, const uint8_t *v)
{
  /* Signed little-endian relative offset */
  int16_t  add = (int16_t) ((uint16_t) v[0] | ((uint16_t) v[1] << 8));
  uint16_t newptr;

  if (g_version == 1)
    newptr = (add < 191) ? 0 : offset_by(0, add - 191);
  else
    newptr = offset_by(ch->dataptr, add);

  if (!newptr)
  {
    ch->priority = 0;
    if (g_cur_channel != 9) note_off(ch);
    ch->dataptr = 0;
    return 2;
  }

  ch->dataptr = newptr;

  if (g_sync_jump_mask & (1u << g_cur_channel)) ch->lock = true;

  /* Negative offset => backward jump => looping track */
  if (add < 0) ch->repeating = true;

  return 0;
}

static int op_jump_to_sub(ADL_CHANNEL *ch, const uint8_t *v)
{
  int16_t add = (int16_t) ((uint16_t) v[0] | ((uint16_t) v[1] << 8));

  if (ch->dataptrStackPos >= 4) return 0;

  ch->dataptrStack[ch->dataptrStackPos++] = ch->dataptr;

  if (g_version < 3)
    ch->dataptr = (add < 191) ? 0 : offset_by(0, add - 191);
  else
    ch->dataptr = offset_by(ch->dataptr, add);

  if (!ch->dataptr) ch->dataptr = ch->dataptrStack[--ch->dataptrStackPos];

  return 0;
}

static int op_return_from_sub(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) v;
  if (!ch->dataptrStackPos)
  {
    ch->priority = 0;
    if (g_cur_channel != 9) note_off(ch);
    ch->dataptr = 0;
    return 2;
  }
  ch->dataptr = ch->dataptrStack[--ch->dataptrStackPos];
  return 0;
}

static int op_set_base_octave(ADL_CHANNEL *ch, const uint8_t *v)
{
  ch->baseOctave = (int8_t) v[0];
  return 0;
}

static int op_stop_channel(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) v;
  ch->priority = 0;
  if (g_cur_channel != 9) note_off(ch);
  ch->dataptr = 0;
  return 2;
}

static int op_play_rest(ADL_CHANNEL *ch, const uint8_t *v)
{
  setup_duration(v[0], ch);
  note_off(ch);
  return v[0] != 0;
}

static int op_write_adlib(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) ch;
  write_opl(v[0], v[1]);
  return 0;
}

static int op_setup_note_duration(ADL_CHANNEL *ch, const uint8_t *v)
{
  setup_note(v[0], ch, false);
  setup_duration(v[1], ch);
  return v[1] != 0;
}

static int op_set_base_note(ADL_CHANNEL *ch, const uint8_t *v)
{
  ch->baseNote = (int8_t) v[0];
  return 0;
}

static int op_setup_instrument(ADL_CHANNEL *ch, const uint8_t *v)
{
  uint16_t inst = get_instrument(v[0]);
  if (inst) setup_instrument(g_cur_reg_offset, inst, ch);
  return 0;
}

static int op_setup_slide(ADL_CHANNEL *ch, const uint8_t *v)
{
  ch->slideTempo    = v[0];
  ch->slideStep     = (int16_t) ((v[1] << 8) | v[2]);
  ch->primaryEffect = 1;
  ch->slideTimer    = 0xFF;
  return 0;
}

static int op_remove_slide(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) v;
  ch->primaryEffect = 0;
  ch->slideStep     = 0;
  return 0;
}

static int op_set_base_freq(ADL_CHANNEL *ch, const uint8_t *v)
{
  ch->baseFreq = v[0];
  return 0;
}

static int op_setup_vibrato(ADL_CHANNEL *ch, const uint8_t *v)
{
  ch->vibratoTempo          = v[0];
  ch->vibratoStepRange      = v[1];
  ch->vibratoStepsCountdown = v[2] + 1;
  ch->vibratoNumSteps       = v[2] << 1;
  ch->vibratoDelay          = v[3];
  ch->primaryEffect         = 2;
  return 0;
}

static int op_set_priority(ADL_CHANNEL *ch, const uint8_t *v)
{
  ch->priority = v[0];
  return 0;
}

static int op_set_tempo(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) ch;
  g_tempo = v[0];
  return 0;
}

static int op_set_channel_tempo(ADL_CHANNEL *ch, const uint8_t *v)
{
  ch->tempo = v[0];
  return 0;
}

static int op_play_note(ADL_CHANNEL *ch, const uint8_t *v)
{
  setup_duration(v[0], ch);
  note_on(ch);
  return v[0] != 0;
}

static int op_setup_duration(ADL_CHANNEL *ch, const uint8_t *v)
{
  setup_duration(v[0], ch);
  return v[0] != 0;
}

static int op_set_extra_level1(ADL_CHANNEL *ch, const uint8_t *v)
{
  ch->opExtraLevel1 = v[0];
  adjust_volume(ch);
  return 0;
}

static int op_pitch_bend(ADL_CHANNEL *ch, const uint8_t *v)
{
  ch->pitchBend = (int8_t) v[0];
  setup_note(ch->rawNote, ch, true);
  return 0;
}

static int op_remove_vibrato(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) v;
  ch->primaryEffect = 0;
  return 0;
}

static int op_nop(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) ch;
  (void) v;
  return 0;
}

static int op_reset_to_global_tempo(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) v;
  ch->tempo = g_tempo;
  return 0;
}

static int op_set_frac_spacing(ADL_CHANNEL *ch, const uint8_t *v)
{
  ch->fractionalSpacing = v[0] & 7;
  return 0;
}

static int op_set_extra_level3(ADL_CHANNEL *ch, const uint8_t *v)
{
  ch->opExtraLevel3 = v[0];
  return 0;
}

static int op_set_am_depth(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) ch;
  if (v[0] & 1)
    g_vibrato_and_am_depth_bits |= 0x80;
  else
    g_vibrato_and_am_depth_bits &= 0x7F;
  write_opl(0xBD, g_vibrato_and_am_depth_bits | g_rhythm_section_bits);
  return 0;
}

static int op_set_vibrato_depth(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) ch;
  if (v[0] & 1)
    g_vibrato_and_am_depth_bits |= 0x40;
  else
    g_vibrato_and_am_depth_bits &= 0xBF;
  write_opl(0xBD, g_vibrato_and_am_depth_bits | g_rhythm_section_bits);
  return 0;
}

static int op_set_duration_random(ADL_CHANNEL *ch, const uint8_t *v)
{
  ch->durationRandomness = v[0];
  return 0;
}

static int op_set_tempo_reset(ADL_CHANNEL *ch, const uint8_t *v)
{
  ch->tempoReset = v[0];
  return 0;
}

/* opcodes that act on another channel */
static void set_level2_of(uint8_t chan, uint8_t level)
{
  uint8_t backup = g_cur_channel;

  g_cur_channel                  = chan;
  g_channels[chan].opExtraLevel2 = level;
  adjust_volume(&g_channels[chan]);
  g_cur_channel = backup;
}

static int op_set_extra_level2(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) ch;
  if (v[0] <= 9) set_level2_of(v[0], v[1]);
  return 0;
}

static int op_change_extra_level2(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) ch;
  if (v[0] <= 9) set_level2_of(v[0], g_channels[v[0]].opExtraLevel2 + v[1]);
  return 0;
}

static int op_change_extra_level1(ADL_CHANNEL *ch, const uint8_t *v)
{
  ch->opExtraLevel1 += v[0];
  adjust_volume(ch);
  return 0;
}

static int op_change_channel_tempo(ADL_CHANNEL *ch, const uint8_t *v)
{
  int tempo = ch->tempo + (int8_t) v[0];

  ch->tempo = clip_u8(tempo, 1, 255);
  return 0;
}

static int op_stop_other_channel(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) ch;
  if (v[0] <= 9)
  {
    g_channels[v[0]].duration = 0;
    g_channels[v[0]].priority = 0;
    g_channels[v[0]].dataptr  = 0;
  }
  return 0;
}

static int op_wait_for_end_of_program(ADL_CHANNEL *ch, const uint8_t *v)
{
  uint16_t ptr = get_program(v[0]);
  uint8_t  chan;

  if (!ptr) return 0;
  chan = data_byte(ptr);
  if (chan > 9 || !g_channels[chan].dataptr) return 0;
  if (g_channels[chan].repeating) ch->repeating = true;
  ch->dataptr -= 2; /* execute this opcode again next time */
  return 2;
}

static int op_clear_channel(ADL_CHANNEL *ch, const uint8_t *v)
{
  uint8_t      chan = v[0];
  uint8_t      offset;
  ADL_CHANNEL *other;

  (void) ch;
  if (chan > 9) return 0;

  other                = &g_channels[chan];
  other->duration      = 0;
  other->priority      = 0;
  other->dataptr       = 0;
  other->opExtraLevel2 = 0;

  if (chan != 9)
  {
    offset = g_reg_offset[chan];
    write_opl(0xC0 + chan, 0x00);
    write_opl(0x43 + offset, 0x3F);
    write_opl(0x83 + offset, 0xFF);
    write_opl(0xB0 + chan, 0x00);
  }
  return 0;
}

static int op_set_beat(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) ch;
  g_beat_divider = g_beat_div_cnt = v[0] >> 1;
  g_callback_timer                = 0xFF;
  g_beat_counter = g_beat_waiting = 0;
  return 0;
}

static int op_wait_for_next_beat(ADL_CHANNEL *ch, const uint8_t *v)
{
  if ((g_beat_counter & v[0]) && g_beat_waiting)
  {
    g_beat_waiting = 0;
    return 0;
  }
  if (!(g_beat_counter & v[0])) ++g_beat_waiting;
  ch->dataptr -= 2;
  ch->duration = 1;
  return 2;
}

/* ---------- Secondary effect ---------- */

static void secondary_effect1(ADL_CHANNEL *ch)
{
  uint16_t data_offset;

  if (g_cur_channel >= ADL_NUM_VOICES) return;
  if (!advance_timer(&ch->secondaryEffectTimer, ch->secondaryEffectTempo)) return;

  if (--ch->secondaryEffectPos < 0) ch->secondaryEffectPos = ch->secondaryEffectSize;

  data_offset = ch->secondaryEffectData + ch->secondaryEffectPos;
  if (data_offset >= g_sound_data_size) return;
  write_opl(ch->secondaryEffectRegbase + g_cur_reg_offset, data_byte(data_offset));
}

static int op_setup_secondary_effect1(ADL_CHANNEL *ch, const uint8_t *v)
{
  long start;

  ch->secondaryEffectTimer = ch->secondaryEffectTempo = v[0];
  ch->secondaryEffectSize = ch->secondaryEffectPos = (int8_t) v[1];
  ch->secondaryEffectRegbase                       = v[2];
  /* values[3..4] = LE offset; original subtracts 191 (driver load bias) */
  ch->secondaryEffectData = (uint16_t) ((uint16_t) v[3] | ((uint16_t) v[4] << 8));
  ch->secondaryEffectData -= 191;

  start = (long) ch->secondaryEffectData + ch->secondaryEffectSize;
  if (start < 0 || start >= (long) g_sound_data_size)
  {
    ch->secondaryEffect = 0;
    return 0;
  }
  ch->secondaryEffect = 1;
  return 0;
}

static int op_remove_secondary_effect1(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) v;
  ch->secondaryEffect = 0;
  return 0;
}

/* ---------- Rhythm section ---------- */

static int op_setup_rhythm_section(ADL_CHANNEL *ch, const uint8_t *v)
{
  uint8_t  backup_chan = g_cur_channel;
  uint8_t  backup_reg  = g_cur_reg_offset;
  uint16_t inst;

  /* Channel 6 – Bass Drum */
  g_cur_channel    = 6;
  g_cur_reg_offset = g_reg_offset[6];
  inst             = get_instrument(v[0]);
  if (inst)
  {
    setup_instrument(g_cur_reg_offset, inst, ch);
    g_op_level_bd = ch->opLevel2;
  }

  /* Channel 7 – Hi-Hat / Snare */
  g_cur_channel    = 7;
  g_cur_reg_offset = g_reg_offset[7];
  inst             = get_instrument(v[1]);
  if (inst)
  {
    setup_instrument(g_cur_reg_offset, inst, ch);
    g_op_level_hh = ch->opLevel1;
    g_op_level_sd = ch->opLevel2;
  }

  /* Channel 8 – Tom / Cymbal */
  g_cur_channel    = 8;
  g_cur_reg_offset = g_reg_offset[8];
  inst             = get_instrument(v[2]);
  if (inst)
  {
    setup_instrument(g_cur_reg_offset, inst, ch);
    g_op_level_tt = ch->opLevel1;
    g_op_level_cy = ch->opLevel2;
  }

  g_channels[6].regBx = v[3] & 0x2F;
  write_opl(0xB6, g_channels[6].regBx);
  write_opl(0xA6, v[4]);
  g_channels[7].regBx = v[5] & 0x2F;
  write_opl(0xB7, g_channels[7].regBx);
  write_opl(0xA7, v[6]);
  g_channels[8].regBx = v[7] & 0x2F;
  write_opl(0xB8, g_channels[8].regBx);
  write_opl(0xA8, v[8]);

  g_rhythm_section_bits = 0x20;
  g_cur_channel         = backup_chan;
  g_cur_reg_offset      = backup_reg;
  return 0;
}

static int op_play_rhythm_section(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) ch;
  /* Key-off instruments that are already on and requested again */
  write_opl(0xBD, (g_rhythm_section_bits & ~(v[0] & 0x1F)) | 0x20);
  g_rhythm_section_bits |= v[0];
  write_opl(0xBD, g_vibrato_and_am_depth_bits | 0x20 | g_rhythm_section_bits);
  return 0;
}

static int op_remove_rhythm_section(ADL_CHANNEL *ch, const uint8_t *v)
{
  (void) ch;
  (void) v;
  g_rhythm_section_bits = 0;
  write_opl(0xBD, g_vibrato_and_am_depth_bits);
  return 0;
}

static int op_set_rhythm_level2(ADL_CHANNEL *ch, const uint8_t *v)
{
  uint8_t ops = v[0], val = v[1];
  (void) ch;
  if (ops & 1)
  {
    g_op_extra_level2_hh = val;
    write_opl(0x51,
              clip_u8(val + g_op_level_hh + g_op_extra_level1_hh + g_op_extra_level2_hh, 0, 0x3F));
  }
  if (ops & 2)
  {
    g_op_extra_level2_cy = val;
    write_opl(0x55,
              clip_u8(val + g_op_level_cy + g_op_extra_level1_cy + g_op_extra_level2_cy, 0, 0x3F));
  }
  if (ops & 4)
  {
    g_op_extra_level2_tt = val;
    write_opl(0x52,
              clip_u8(val + g_op_level_tt + g_op_extra_level1_tt + g_op_extra_level2_tt, 0, 0x3F));
  }
  if (ops & 8)
  {
    g_op_extra_level2_sd = val;
    write_opl(0x54,
              clip_u8(val + g_op_level_sd + g_op_extra_level1_sd + g_op_extra_level2_sd, 0, 0x3F));
  }
  if (ops & 16)
  {
    g_op_extra_level2_bd = val;
    write_opl(0x53,
              clip_u8(val + g_op_level_bd + g_op_extra_level1_bd + g_op_extra_level2_bd, 0, 0x3F));
  }
  return 0;
}

/* Opcode table */
typedef int (*ADL_OPCODE_FN)(ADL_CHANNEL *, const uint8_t *);
typedef struct
{
  ADL_OPCODE_FN fn;
  uint8_t       values;
} ADL_OPCODE;

static const ADL_OPCODE g_opcode_table[] = {/*  0 */ {op_set_repeat, 1},
                                            /*  1 */ {op_check_repeat, 2},
                                            /*  2 */ {op_setup_program, 1},
                                            /*  3 */ {op_set_note_spacing, 1},
                                            /*  4 */ {op_jump, 2},
                                            /*  5 */ {op_jump_to_sub, 2},
                                            /*  6 */ {op_return_from_sub, 0},
                                            /*  7 */ {op_set_base_octave, 1},
                                            /*  8 */ {op_stop_channel, 0},
                                            /*  9 */ {op_play_rest, 1},
                                            /* 10 */ {op_write_adlib, 2},
                                            /* 11 */ {op_setup_note_duration, 2},
                                            /* 12 */ {op_set_base_note, 1},
                                            /* 13 */ {op_setup_secondary_effect1, 5},
                                            /* 14 */ {op_stop_other_channel, 1},
                                            /* 15 */ {op_wait_for_end_of_program, 1},
                                            /* 16 */ {op_setup_instrument, 1},
                                            /* 17 */ {op_setup_slide, 3},
                                            /* 18 */ {op_remove_slide, 0},
                                            /* 19 */ {op_set_base_freq, 1},
                                            /* 20 */ {op_stop_channel, 0},
                                            /* 21 */ {op_setup_vibrato, 4},
                                            /* 22 */ {op_stop_channel, 0},
                                            /* 23 */ {op_stop_channel, 0},
                                            /* 24 */ {op_stop_channel, 0},
                                            /* 25 */ {op_stop_channel, 0},
                                            /* 26 */ {op_set_priority, 1},
                                            /* 27 */ {op_stop_channel, 0},
                                            /* 28 */ {op_set_beat, 1},
                                            /* 29 */ {op_wait_for_next_beat, 1},
                                            /* 30 */ {op_set_extra_level1, 1},
                                            /* 31 */ {op_stop_channel, 0},
                                            /* 32 */ {op_setup_duration, 1},
                                            /* 33 */ {op_play_note, 1},
                                            /* 34 */ {op_stop_channel, 0},
                                            /* 35 */ {op_stop_channel, 0},
                                            /* 36 */ {op_set_frac_spacing, 1},
                                            /* 37 */ {op_stop_channel, 0},
                                            /* 38 */ {op_set_tempo, 1},
                                            /* 39 */ {op_remove_secondary_effect1, 0},
                                            /* 40 */ {op_stop_channel, 0},
                                            /* 41 */ {op_set_channel_tempo, 1},
                                            /* 42 */ {op_stop_channel, 0},
                                            /* 43 */ {op_set_extra_level3, 1},
                                            /* 44 */ {op_set_extra_level2, 2},
                                            /* 45 */ {op_change_extra_level2, 2},
                                            /* 46 */ {op_set_am_depth, 1},
                                            /* 47 */ {op_set_vibrato_depth, 1},
                                            /* 48 */ {op_change_extra_level1, 1},
                                            /* 49 */ {op_stop_channel, 0},
                                            /* 50 */ {op_stop_channel, 0},
                                            /* 51 */ {op_clear_channel, 1},
                                            /* 52 */ {op_stop_channel, 0},
                                            /* 53 */ {op_nop, 2}, /* changeNoteRandomly */
                                            /* 54 */ {op_remove_vibrato, 0},
                                            /* 55 */ {op_stop_channel, 0},
                                            /* 56 */ {op_stop_channel, 0},
                                            /* 57 */ {op_pitch_bend, 1},
                                            /* 58 */ {op_reset_to_global_tempo, 0},
                                            /* 59 */ {op_nop, 0},
                                            /* 60 */ {op_set_duration_random, 1},
                                            /* 61 */ {op_change_channel_tempo, 1},
                                            /* 62 */ {op_stop_channel, 0},
                                            /* 63 */ {op_nop, 2}, /* callback46 */
                                            /* 64 */ {op_nop, 0},
                                            /* 65 */ {op_setup_rhythm_section, 9},
                                            /* 66 */ {op_play_rhythm_section, 1},
                                            /* 67 */ {op_remove_rhythm_section, 0},
                                            /* 68 */ {op_set_rhythm_level2, 2},
                                            /* 69 */ {op_nop, 2}, /* changeRhythmLevel1 */
                                            /* 70 */ {op_nop, 2}, /* setRhythmLevel1 */
                                            /* 71 */ {op_nop, 1}, /* setSoundTrigger */
                                            /* 72 */ {op_set_tempo_reset, 1},
                                            /* 73 */ {op_nop, 2}, /* callback56 */
                                            /* 74 */ {op_stop_channel, 0}};

#define ADL_OPCODE_TABLE_SIZE (sizeof(g_opcode_table) / sizeof(g_opcode_table[0]))

/* =========================================================
 * Driver core
 * ========================================================= */

static void setup_programs(void)
{
  ADL_QUEUE_ENTRY *entry;
  uint16_t         ptr;
  int              chan, priority;
  ADL_CHANNEL     *channel;

  if (g_program_queue_start == g_program_queue_end && !g_program_queue[g_program_queue_start].data)
    return;

  entry = &g_program_queue[g_program_queue_start];
  ptr   = entry->data;
  if (!ptr) return;

  entry->data           = 0;
  g_program_queue_start = (g_program_queue_start + 1) & 15;

  if (!has_bytes(ptr, 2)) return;

  chan = data_byte(ptr++);
  if (chan > 9 || (chan < 9 && !has_bytes(ptr, 2))) return;

  priority = data_byte(ptr++);
  channel  = &g_channels[chan];

  if (priority >= channel->priority)
  {
    init_channel(channel);
    channel->priority       = (uint8_t) priority;
    channel->dataptr        = ptr;
    channel->tempo          = 0xFF;
    channel->timer          = 0xFF;
    channel->duration       = 1;
    channel->volumeModifier = (chan <= 5) ? g_music_volume : g_sfx_volume;
    init_adlib_channel((uint8_t) chan);
    g_program_start_timeout = 2;
  }
}

static void execute_programs(void)
{
  int c;

  for (c = 9; c >= 0; c--)
  {
    ADL_CHANNEL *ch     = &g_channels[c];
    int          result = 1;

    if (!ch->dataptr) continue;
    if (ch->lock && (g_sync_jump_mask & (1 << c))) continue;

    g_cur_channel    = (uint8_t) c;
    g_cur_reg_offset = (c < ADL_NUM_VOICES) ? g_reg_offset[c] : 0;

    if (ch->tempoReset) ch->tempo = g_tempo;

    if (advance_timer(&ch->timer, ch->tempo))
    {
      if (--ch->duration)
      {
        if (ch->duration == ch->spacing2) note_off(ch);
        if (ch->duration == ch->spacing1 && c != 9) note_off(ch);
      }
      else
        result = 0;
    }

    while (result == 0 && ch->dataptr)
    {
      uint8_t values[9]; /* largest operand count */
      uint8_t i;
      uint8_t opcode = 0xFF;
      if (has_bytes(ch->dataptr, 1)) opcode = data_byte(ch->dataptr++);

      if (opcode & 0x80)
      {
        opcode &= 0x7F;
        if (opcode >= ADL_OPCODE_TABLE_SIZE)
        {
          result = op_stop_channel(ch, NULL);
          break;
        }
        {
          const ADL_OPCODE *op = &g_opcode_table[opcode];
          if (!has_bytes(ch->dataptr, op->values))
          {
            result = op_stop_channel(ch, NULL);
            break;
          }
          for (i = 0; i < op->values; i++)
            values[i] = data_byte(ch->dataptr++);
          result = op->fn(ch, values);
        }
      }
      else
      {
        if (!has_bytes(ch->dataptr, 1))
        {
          result = op_stop_channel(ch, NULL);
          break;
        }
        {
          uint8_t duration = data_byte(ch->dataptr++);
          setup_note(opcode, ch, false);
          note_on(ch);
          setup_duration(duration, ch);
          result = (duration != 0);
        }
      }
    }

    if (result == 1)
    {
      if (ch->primaryEffect == 1)
        primary_effect_slide(ch);
      else if (ch->primaryEffect == 2)
        primary_effect_vibrato(ch);

      if (ch->secondaryEffect == 1) secondary_effect1(ch);
    }
  }
}

static void callback(void)
{
  if (g_program_start_timeout)
    g_program_start_timeout--;
  else
    setup_programs();

  execute_programs();

  if (advance_timer(&g_callback_timer, g_tempo))
  {
    if (g_beat_div_cnt)
    {
      if (--g_beat_div_cnt == 0)
      {
        g_beat_div_cnt = g_beat_divider;
        g_beat_counter++;
      }
    }
  }
}