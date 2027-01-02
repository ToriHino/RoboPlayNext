/*
 * AMD: AMUSiC Adlib Tracker player implementation for RoboPlay
 */

#include <string.h>

#include "player_interface.h"
#include "opl.h"
#include "amd.h"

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
  return "AMUSiC Adlib Tracker player V1.2 by RoboSoft";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
const char *get_song_title(void)
{
  return g_song_name;
}

/* =========================================================
 * Player interface: get_song_author
 *
 * Return the author of the currently loaded song.
 * ========================================================= */
const char *get_song_author(void)
{
  return g_author;
}

/* =========================================================
 * Player interface: get_song_description
 *
 * Get additional description of currently loaded song
 * ========================================================= */
const char *get_song_description(void)
{
  if (g_amd_header.version == PACKED_MODULE)
    return "Packed module";
  else
    return "Unpacked module";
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
  return g_refresh;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified AMD file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char *file_name)
{
  g_player_interface->file_open(file_name);

  g_player_interface->file_read(&g_amd_header, sizeof(AMD_HEADER));

  if (strncmp(g_amd_header.id, "<o\xefQU\xeeRoR", ID_SIZE) &&
      strncmp(g_amd_header.id, "MaDoKaN96", ID_SIZE))
  {
    g_player_interface->file_close();
    return false;
  }

  // Set used audio to OPL2
  g_player_interface->use_audio_type(AUDIO_TYPE_OPL2);

  strncpy(g_song_name, g_amd_header.title, NAME_SIZE);
  g_song_name[NAME_SIZE] = '\0';

  strncpy(g_author, g_amd_header.author, NAME_SIZE);
  g_author[NAME_SIZE] = '\0';

  for (uint8_t i = 0; i < MAX_PATTERN_NUMBER + 1; i++)
  {
    g_segments[i].isAllocated = false;
  }

  uint8_t segment                       = 0;
  g_segments[segment].allocated_segment = g_player_interface->memory_get_initial_segment();
  g_segments[segment].isAllocated       = true;

  g_player_interface->memory_activate_segment(g_segments[segment].allocated_segment);

  if (g_amd_header.version == PACKED_MODULE)
  {
    g_player_interface->file_read(g_track_order, (g_amd_header.max_pattern_number + 1) *
                                                     NUMBER_OF_CHANNELS * sizeof(uint16_t));
    g_player_interface->file_read(&g_number_of_tracks, sizeof(uint16_t));

    /* From here on, everything is read through the buffered reader */
    s_read_pos = 0;
    s_read_len = 0;

    uint8_t active_segment = segment;

    /* 16-bit counter: a module can hold up to 128 * 9 = 1152 tracks */
    for (uint16_t track = 0; track < g_number_of_tracks; track++)
    {
      uint16_t track_position = read_byte();
      track_position |= (uint16_t) read_byte() << 8;

      uint8_t pattern_nr = track_position / NUMBER_OF_CHANNELS;
      uint8_t channel    = track_position % NUMBER_OF_CHANNELS;

      segment = pattern_nr / PATTERNS_PER_SEGMENT;
      if (!g_segments[segment].isAllocated)
      {
        g_segments[segment].allocated_segment = g_player_interface->memory_allocate_segment();
        g_segments[segment].isAllocated       = true;
      }

      if (segment != active_segment)
      {
        g_player_interface->memory_activate_segment(g_segments[segment].allocated_segment);
        active_segment = segment;
      }

      AMD_PATTERN *pattern =
          (AMD_PATTERN *) (SONG_BASE_ADDRESS +
                           (pattern_nr % PATTERNS_PER_SEGMENT) * sizeof(AMD_PATTERN));

      /* Step through the lines with a pointer instead of 2D indexing */
      AMD_EVENT *event = &pattern->lines[0][channel];

      uint8_t track_line = 0;
      do
      {
        uint8_t buffer = read_byte();
        if (buffer & 0x80)
        {
          /* Run of empty events, clamped to the end of the pattern */
          uint8_t count = buffer & 0x7f;
          if (count > MAX_PATTERN_LINE + 1 - track_line) count = MAX_PATTERN_LINE + 1 - track_line;

          track_line += count;
          while (count--)
          {
            event->data_1 = 0x00;
            event->data_2 = 0x00;
            event->data_3 = 0x00;
            event += NUMBER_OF_CHANNELS;
          }
        }
        else
        {
          event->data_1 = buffer;
          event->data_2 = read_byte();
          event->data_3 = read_byte();
          event += NUMBER_OF_CHANNELS;

          track_line++;
        }
      } while (track_line <= MAX_PATTERN_LINE);
    }
  }
  else if (g_amd_header.version == NORMAL_MODULE)
  {
    /* Track order is the identity mapping; use counters instead of / and % */
    uint16_t track_index = 0;
    for (uint8_t p = 0; p <= g_amd_header.max_pattern_number; p++)
    {
      for (uint8_t c = 0; c < NUMBER_OF_CHANNELS; c++)
        g_track_order[p][c] = track_index++;
    }

    uint16_t bytes_left = (g_amd_header.max_pattern_number + 1) * NUMBER_OF_CHANNELS * EVENT_SIZE *
                          (MAX_PATTERN_LINE + 1);
    while (bytes_left)
    {
      uint16_t bytes_read =
          g_player_interface->file_read(SONG_BASE, PATTERNS_PER_SEGMENT * NUMBER_OF_CHANNELS *
                                                       EVENT_SIZE * (MAX_PATTERN_LINE + 1));

      if (bytes_left > bytes_read)
        bytes_left -= bytes_read;
      else
        bytes_left = 0;

      if (bytes_left)
      {
        segment++;
        g_segments[segment].allocated_segment = g_player_interface->memory_allocate_segment();
        g_segments[segment].isAllocated       = true;
        g_player_interface->memory_activate_segment(g_segments[segment].allocated_segment);
      }
    }
  }
  else
  {
    g_player_interface->file_close();
    return false;
  }

  g_player_interface->file_close();

  prepare_track_order();

  return true;
}

/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(const uint8_t subsong)
{
  subsong;

  OPL_1_WRITE(0x01, 0x20); /* Allow waveforms */
  OPL_1_WRITE(0x08, 0x00); /* No split point */

  g_regbd = 0x00;
  OPL_1_WRITE(0xBD, g_regbd); /* No drums, etc. */

  g_position = 0;
  g_row      = 0;

  g_break_state   = false;
  g_break_line    = 0;
  g_break_pattern = 0;

  g_refresh = DEFAULT_REFRESH;
  g_speed   = DEFAULT_SPEED;
  g_delay   = 1;

  for (uint8_t i = 0; i < NUMBER_OF_CHANNELS; i++)
  {
    g_last_events[i].instrument = 0;
    g_last_events[i].volume     = 0;
    g_last_events[i].pitch      = 0;
    g_last_events[i].octave     = 0;

    g_last_events[i].frequency            = 0;
    g_last_events[i].portamento_frequency = 0;

    g_last_events[i].arpeggio = 0;

    g_last_events[i].command    = 0;
    g_last_events[i].parameters = 0;

    g_last_events[i].carrier_volume   = 0;
    g_last_events[i].modulator_volume = 0;

    g_last_events[i].tens         = 0;
    g_last_events[i].ones         = 0;
    g_last_events[i].index        = i;
    g_last_events[i].op           = OPL_OPERATOR_OFFSET[i];
    g_last_events[i].levels_known = false;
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
  if (g_speed == 0) g_speed = DEFAULT_SPEED;

  if (g_delay == 0) g_delay = g_speed;

  g_delay--;
  if (g_delay != 0)
  {
    /* Effects run on every timer tick, including the row-processing tick. */
    handle_fx();
  }
  else
  {
    const uint16_t *order      = g_track_order[g_amd_header.patterns[g_position]];
    const uint16_t  row_offset = (uint8_t) g_row * (NUMBER_OF_CHANNELS * EVENT_SIZE);
    uint8_t         active     = 0xFF; /* only switch segments when needed */
    AMD_LAST_EVENT *c          = g_last_events;

    for (uint8_t i = NUMBER_OF_CHANNELS; i; i--, c++)
    {
      const uint16_t track   = *order++; /* pattern number << 8 | column offset */
      const uint8_t  pattern = track >> 8;
      const uint8_t  segment = g_pattern_segment[pattern];

      if (segment != active)
      {
        active = segment;
        g_player_interface->memory_activate_segment(g_segments[segment].allocated_segment);
      }

      const uint8_t *event =
          (const uint8_t *) (g_pattern_address[pattern] + row_offset + (uint8_t) track);
      const uint8_t data_1 = event[0];
      const uint8_t data_2 = event[1];
      const uint8_t data_3 = event[2];

      g_current_event.pitch      = data_3 >> 4;
      g_current_event.octave     = (data_3 & 0x0e) >> 1;
      g_current_event.instrument = (data_2 >> 4) + ((data_3 & 1) << 4);
      g_current_event.command    = data_2 & 0x0f;
      g_current_event.parameters = data_1 & 0x7f;

      channel_update(c);
    }

    g_delay = g_speed;
    if (g_delay == 0) g_delay = DEFAULT_SPEED;

    if (g_break_state)
    {
      g_break_state = false;
      g_position    = g_break_pattern;
      g_row         = g_break_line;
    }
    else
    {
      g_row++;
    }

    if (g_row > MAX_PATTERN_LINE)
    {
      g_position++;
      g_row = 0;
    }

    if (g_position >= g_amd_header.length)
    {
      g_row      = 0;
      g_position = 0;
    }
  }

  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */

static uint8_t read_byte(void)
{
  if (s_read_pos == s_read_len)
  {
    s_read_len = g_player_interface->file_read(s_read_buffer, READ_BUFFER_SIZE);
    s_read_pos = 0;

    /* EOF guard: keeps the loaders terminating on truncated files */
    if (!s_read_len) return 0;
  }

  return s_read_buffer[s_read_pos++];
}

/* Replace the track numbers in g_track_order by (pattern number << 8 | column
 * offset) and note where each pattern is, so playback needs no divisions. */
static void prepare_track_order(void)
{
  uint8_t  segment = 0, in_segment = 0;
  uint16_t address = SONG_BASE_ADDRESS;

  for (uint8_t p = 0; p < NUMBER_OF_PATTERNS; p++)
  {
    g_pattern_segment[p] = segment;
    g_pattern_address[p] = address;

    address += sizeof(AMD_PATTERN);
    if (++in_segment == PATTERNS_PER_SEGMENT)
    {
      in_segment = 0;
      address    = SONG_BASE_ADDRESS;
      segment++;
    }
  }

  uint16_t *order = &g_track_order[0][0];
  for (uint16_t n = NUMBER_OF_PATTERNS * NUMBER_OF_CHANNELS; n; n--, order++)
  {
    const uint16_t track = *order;
    *order               = (uint16_t) ((track / NUMBER_OF_CHANNELS) << 8) |
                           (uint8_t) ((track % NUMBER_OF_CHANNELS) * EVENT_SIZE);
  }
}

static void channel_update(AMD_LAST_EVENT *c)
{
  const uint8_t command    = g_current_event.command;
  const uint8_t parameters = g_current_event.parameters;
  const bool    note       = g_current_event.pitch && command != CMD_PORTAMENTO;

  /* Instrument change? */
  if (g_current_event.instrument)
  {
    c->instrument = g_current_event.instrument;
    c->volume     = 0x3f;
    c->data       = g_amd_header.instruments[c->instrument - 1].data;
  }

  /* Pitch change? */
  if (note)
  {
    c->pitch     = g_current_event.pitch;
    c->octave    = g_current_event.octave;
    c->frequency = get_frequency(c->pitch, c->octave);
  }
  else
    channel_set_volume(c);

  /* Check the FX */
  c->command = command;
  if (parameters != c->parameters)
  {
    uint8_t rest = parameters, tens = 0;
    while (rest >= 10)
    {
      rest -= 10;
      tens++;
    }
    c->parameters = parameters;
    c->tens       = tens;
    c->ones       = rest;
  }

  switch (command)
  {
  case CMD_ARPEGGIO:
    c->arpeggio = 0;
    break;
  case CMD_TONE_SLIDE_UP:
    slide_frequency_up(c);
    break;
  case CMD_TONE_SLIDE_DOWN:
    slide_frequency_down(c);
    break;
  case CMD_SET_VOL:
    c->volume = parameters;
    channel_set_volume(c);
    break;
  case CMD_JUMP_TO_PATTERN:
    jump_pattern();
    break;
  case CMD_PATTERN_BREAK:
    pattern_break();
    break;
  case CMD_SET_SPEED:
    set_song_speed();
    break;
  case CMD_PORTAMENTO:
    if (g_current_event.pitch)
      c->portamento_frequency = get_frequency(g_current_event.pitch, g_current_event.octave);
    tone_portamento(c);
    break;
  case CMD_EXTENDED:
    extended_command(c);
    break;
  }

  if (note) channel_play_note(c);
}

static void channel_set_volume(AMD_LAST_EVENT *c)
{
  if (!c->instrument) return;

  const uint8_t *data = c->data;
  const uint8_t  base = g_volume_table[c->volume] ^ 0x3f;

  uint8_t carrier = base + (c->carrier_volume & 0x3f);
  if (carrier > 0x3f) carrier = 0x3f;
  carrier |= data[6] & 0xC0;

  uint8_t modulator = c->modulator_volume & 0x3f;
  if (data[10] & 1)
  {
    modulator += base;
    if (modulator > 0x3f) modulator = 0x3f;
  }
  modulator |= data[1] & 0xC0;

  /* most rows change nothing: skip the (slow) chip writes then */
  if (!c->levels_known || carrier != c->car_out)
    OPL_1_WRITE(OPL_REG_KSL_LEVEL + 3 + c->op, carrier);
  if (!c->levels_known || modulator != c->mod_out)
    OPL_1_WRITE(OPL_REG_KSL_LEVEL + c->op, modulator);

  c->car_out      = carrier;
  c->mod_out      = modulator;
  c->levels_known = true;
}

static void channel_play_note(AMD_LAST_EVENT *c)
{
  if (!c->instrument) return;

  const uint8_t *data = c->data;

  OPL_1_WRITE(0xB0 + c->index, 0x00);

  c->modulator_volume = data[1] & 0x3f;
  c->carrier_volume   = data[6] & 0x3f;

  if (g_current_event.command == CMD_INTENSITY) set_carrier_modulator_volume(c);

  uint8_t        reg = OPL_REG_AM_VIB + c->op;
  const uint8_t *op  = data;
  for (uint8_t i = 4; i; i--, op++)
  {
    OPL_1_WRITE(reg, op[0]);
    reg += 0x03;
    OPL_1_WRITE(reg, op[5]);
    reg += 0x20 - 0x03;
  }

  reg += 0x40;
  OPL_1_WRITE(reg, data[4]);
  reg += 0x03;
  OPL_1_WRITE(reg, data[9]);

  c->levels_known = false; /* the loop above wrote the raw levels */
  channel_set_volume(c);

  OPL_1_WRITE(0xC0 + c->index, data[10]);

  set_frequency(c->index, c->frequency);
}

static void handle_fx(void)
{
  AMD_LAST_EVENT *c = g_last_events;

  for (uint8_t i = NUMBER_OF_CHANNELS; i; i--, c++)
  {
    switch (c->command)
    {
    case CMD_ARPEGGIO:
      if (c->parameters) arpeggio(c); /* command 0 without parameters = nothing */
      break;
    case CMD_TONE_SLIDE_UP:
      slide_frequency_up(c);
      break;
    case CMD_TONE_SLIDE_DOWN:
      slide_frequency_down(c);
      break;
    case CMD_PORTAMENTO:
      tone_portamento(c);
      break;
    case CMD_EXTENDED:
      if (c->tens == CMD_EXT_SLIDE_VOL_UP_FAST)
        slide_volume_up(c);
      else if (c->tens == CMD_EXT_SLIDE_VOL_DOWN_FAST)
        slide_volume_down(c);
      break;
    }
  }
}

static void arpeggio(AMD_LAST_EVENT *c)
{
  uint8_t step = c->arpeggio + 1;
  if (step > 2) step = 0;
  c->arpeggio = step;

  uint8_t pitch = c->pitch;
  if (!pitch) return; /* no note played on this channel yet */

  if (step == 1)
  {
    if (g_delay > 1) pitch += c->tens;
  }
  else if (step == 2)
  {
    if (g_delay > 2) pitch += c->ones;
  }

  uint8_t octave = c->octave;
  if (pitch > 12)
  {
    pitch -= 12;
    octave++;

    if (octave > 7)
    {
      octave = 7;
      pitch  = 12;
    }
  }

  set_frequency(c->index, get_frequency(pitch, octave));
}

static void tone_portamento(AMD_LAST_EVENT *c)
{
  int16_t       frequency = c->frequency;
  const int16_t target    = c->portamento_frequency;

  if (frequency > target)
  {
    frequency -= c->parameters;
    if (frequency < target) frequency = target;
  }
  else
  {
    frequency += c->parameters;
    if (frequency > target) frequency = target;
  }
  c->frequency = frequency;
  set_frequency(c->index, frequency);
}

static void slide_frequency_up(AMD_LAST_EVENT *c)
{
  int16_t frequency = c->frequency + c->parameters;

  if (frequency > (FREQ_RANGE * 7) + 305) frequency = (FREQ_RANGE * 7) + 305;

  c->frequency = frequency;
  set_frequency(c->index, frequency);
}

static void slide_frequency_down(AMD_LAST_EVENT *c)
{
  int16_t frequency = c->frequency - c->parameters;

  if (frequency < 0) frequency = 0;

  c->frequency = frequency;
  set_frequency(c->index, frequency);
}

static void jump_pattern(void)
{
  g_break_line    = g_row + 2;
  g_break_pattern = g_current_event.parameters;
  g_break_state   = true;
}

static void pattern_break(void)
{
  g_break_line    = g_current_event.parameters & 0x3f;
  g_break_pattern = g_position + 1;
  g_break_state   = true;
}

static void set_song_speed(void)
{
  if (g_current_event.parameters == 0)
  {
    g_speed = DEFAULT_SPEED;
    if (g_refresh != DEFAULT_REFRESH)
    {
      g_refresh = DEFAULT_REFRESH;
      g_player_interface->update_refresh_rate();
    }
  }
  else if (g_current_event.parameters <= 31)
  {
    g_speed = g_current_event.parameters;
    if (g_delay == 0) g_delay = g_speed;
  }
  else
  {
    if (g_refresh != (float) g_current_event.parameters)
    {
      g_refresh = (float) g_current_event.parameters;
      g_player_interface->update_refresh_rate();
    }
  }

  if (g_speed == 0) g_speed = DEFAULT_SPEED;

  if (g_refresh <= 0.0f) g_refresh = DEFAULT_REFRESH;
}

static void set_carrier_modulator_volume(AMD_LAST_EVENT *c)
{
  /* c->tens / c->ones are the digits of the parameters of this row */
  if (c->ones) c->modulator_volume = (c->ones * 7) ^ 0x3f;

  if (c->tens) c->carrier_volume = (c->tens * 7) ^ 0x3f;
}

static void extended_command(AMD_LAST_EVENT *c)
{
  switch (c->tens)
  {
  case CMD_EXT_CELL_TREMOLO:
    if (c->ones)
      g_regbd |= 0x80;
    else
      g_regbd &= 0x7f;

    OPL_1_WRITE(0xBD, g_regbd);
    break;
  case CMD_EXT_CELL_VIBRATO:
    if (c->ones)
      g_regbd |= 0x40;
    else
      g_regbd &= 0xbf;

    OPL_1_WRITE(0xBD, g_regbd);
    break;
  case CMD_EXT_SLIDE_VOL_UP_FAST:
  case CMD_EXT_SLIDE_VOL_UP_FINE:
    slide_volume_up(c);
    break;
  case CMD_EXT_SLIDE_VOL_DOWN_FAST:
  case CMD_EXT_SLIDE_VOL_DOWN_FINE:
    slide_volume_down(c);
    break;
  }
}

static void slide_volume_up(AMD_LAST_EVENT *c)
{
  c->volume += c->ones;

  if (c->volume > 0x3f) c->volume = 0x3f;

  channel_set_volume(c);
}

static void slide_volume_down(AMD_LAST_EVENT *c)
{
  if (c->volume > c->ones)
    c->volume -= c->ones;
  else
    c->volume = 0;

  channel_set_volume(c);
}

static uint16_t get_frequency(const uint8_t pitch, const uint8_t octave)
{
  uint16_t frequency = OPL_NOTE_FREQUENCIES[pitch - 1] - FREQ_START;

  for (uint8_t i = octave; i; i--)
    frequency += FREQ_RANGE;

  return frequency;
}

static void set_frequency(const uint8_t channel, int16_t frequency)
{
  uint8_t octave = 0;

  /* at most 7 subtractions: far cheaper than a signed divide and modulo */
  while (frequency >= FREQ_RANGE)
  {
    frequency -= FREQ_RANGE;
    octave++;
  }
  const uint16_t pitch = frequency + FREQ_START;

  OPL_1_WRITE(0xA0 + channel, pitch & 0xff);

  OPL_1_WRITE(0xB0 + channel, ((octave << 2) + (pitch >> 8)) | 0x20);
}
