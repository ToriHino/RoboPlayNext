/*
 * PRO: Pro-Tracker player implementation for RoboPlay
 */

#include <string.h>

#include "opll.h"

#include "player_interface.h"
#include "pro.h"

#define SONG_END (SONG_BASE + SONG_DATA_SIZE)

#define NR_OF_CUSTOM_INSTRUMENTS                                                                   \
  (sizeof(g_pro_header.original_instruments) / sizeof(g_pro_header.original_instruments[0]))

#define NR_OF_INSTRUMENT_VOLUMES                                                                   \
  (sizeof(g_pro_header.instrument_volumes) / sizeof(g_pro_header.instrument_volumes[0]))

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
  return "Pro-Tracker player V1.1 by RoboSoft";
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
 * Return an additional description of the currently loaded song.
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
  // Set to a fixed refresh rate of 50 Hz
  return 50.0f;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified PRO file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char *file_name)
{
  // Set used audio to OPLL
  g_player_interface->use_audio_type(AUDIO_TYPE_OPLL);

  g_player_interface->file_open(file_name);

  // First read and check the header
  g_player_interface->file_read(&g_pro_header, sizeof(PRO_HEADER));
  if (strncmp(g_pro_header.signature, "PT10", sizeof(g_pro_header.signature)))
  {
    g_player_interface->file_close();
    return false;
  }

  if (g_pro_header.song_length == 0 || g_pro_header.song_length > MAX_SONG_LENGTH)
  {
    g_player_interface->file_close();
    return false;
  }

  // Read pattern list
  g_player_interface->file_read(g_pattern_list, g_pro_header.song_length);

  // Read rest of the song data
  g_player_interface->file_read_to_segment(0, SONG_DATA_SIZE);

  g_player_interface->file_close();

  // Update song name and author
  strncpy(g_song_name, g_pro_header.song_name, SONG_NAME_LENGTH);
  g_song_name[SONG_NAME_LENGTH] = '\0';

  strncpy(g_author, g_pro_header.author, AUTHOR_LENGTH);
  g_author[AUTHOR_LENGTH] = '\0';

  return true;
}

/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(const uint8_t subsong)
{
  // No subsongs supported for this format
  subsong;

  g_speed       = g_pro_header.speed ? g_pro_header.speed : 1;
  g_speed_count = g_speed;

  g_song_ended = false;

  g_transpose = 0;

  // Select first pattern
  g_pattern_index = 0xFF;
  next_pattern();

  // Set initial instruments on all channels
  for (uint8_t i = 0; i < NR_OF_FM_CHANNELS; i++)
  {
    set_instrument_data(i, g_pro_header.start_instruments[i]);
    g_channel_data[i].slide_data.value     = 0;
    g_channel_data[i].slide_data.remainder = 0;
    g_channel_data[i].slide_data.type      = SLIDE_TYPE_OFF;

    g_channel_data[i].flip_data.counter = 0;
    g_channel_data[i].flip_data.value   = 0;

    g_channel_data[i].pitch_value = 0;
  }

  // Update for  initial instruments and frequencies
  update_registers();

  // Set drum settings
  set_drum_volumes(g_pro_header.drum_volume);
  set_drum_frequencies();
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
  // First handle the slides
  handle_slide();

  // See if a new pattern line needs to be played
  g_speed_count++;
  if (g_speed_count >= g_speed)
  {
    g_speed_count = 0;

    // The last line has now been played for its full duration
    if (g_song_ended) return false;

    // Stop all slides
    for (uint8_t i = 0; i < NR_OF_FM_CHANNELS; i++)
      g_channel_data[i].slide_data.type = SLIDE_TYPE_OFF;

    unpack_line();

    // Is the pattern finished?
    g_line_count++;
    if (g_line_count >= NR_OF_LINES)
    {
      // End of the song: play this last line, then stop at the next line
      if (!next_pattern()) g_song_ended = true;
    }

    // Play new pattern line for all cahnnels
    for (uint8_t i = 0; i < NR_OF_FM_CHANNELS; i++)
    {
      if (g_line_buffer[i]) play_data(i, g_line_buffer[i]);
    }

    uint8_t command    = g_line_buffer[6] & 0x0F;
    uint8_t drum_value = (g_line_buffer[6] >> 4) & 0x0F;

    // Handle the command on this line
    uint8_t value = g_line_buffer[7];
    switch (command)
    {
    case 0x0F:
      set_speed(value);
      break;
    case 0x0E:
      // Timer byte
      break;
    case 0x0D:
      set_drum_volumes(value);
      break;
    case 0x0C:
      // CAPS led
      break;
    case 0x0B:
      g_pattern_index = value - 1;
      g_song_ended    = !next_pattern();
      break;
    case 0x0A:
      // Note: when this is on the last line of a pattern, the line counter
      // has already advanced to the next pattern, so this skips one
      // pattern. This matches the original player. To avoid it, use
      // "if(g_line_count && !next_pattern()) return false;" instead.
      if (!next_pattern()) g_song_ended = true;
      break;
    case 0x09:
      if (value > 0x0F)
        g_transpose = ~(value & 0x0F) + 1;
      else
        g_transpose = value & 0x0F;
      break;
    default:
      // Commands 0x01 - 0x08 set a byte of the custom instrument.
      // Command 0 means "no command" and must not touch anything.
      if (command >= 1 && command <= INSTRUMENT_LENGTH)
      {
        g_original_instrument[command - 1] = value;
        flag_custom_instrument_update();
      }
      break;
    }

    // Play FM drums when needed
    if (drum_value) play_drums(drum_value);
  }

  // Update instrument and frequencies for all channels
  update_registers();

  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */

/*
 * Advances to the next pattern
 */
bool next_pattern(void)
{
  g_pattern_index++;
  if (g_pattern_index >= g_pro_header.song_length) return false;

  g_pattern_data = SONG_BASE;
  for (uint8_t i = 0; i < g_pattern_list[g_pattern_index]; i++)
  {
    uint16_t offset = *g_pattern_data++;
    offset += 256 * (uint16_t) *g_pattern_data++;

    g_pattern_data += offset;
    if (g_pattern_data + PATTERN_SIZE_BYTES > SONG_END) return false;
  }

  /* Skip pattern size bytes */
  g_pattern_data += PATTERN_SIZE_BYTES;

  g_toggle     = false;
  g_count      = 0;
  g_line_count = 0;

  return true;
}

/*
 * Decodes next line of a pattern.
 */
void unpack_line(void)
{
  uint8_t index = 0;
  do
  {
    if (!g_count)
    {
      g_toggle = !g_toggle;
      g_count  = *g_pattern_data++;
    }

    if (g_count)
    {
      if (g_toggle)
      {
        /* Data bytes */
        do
        {
          g_line_buffer[index++] = *g_pattern_data++;
          g_count--;
        } while (g_count && (index < LINE_SIZE));
      }
      else
      {
        // Zero bytes
        do
        {
          g_line_buffer[index++] = 0x00;
          g_count--;
        } while (g_count && (index < LINE_SIZE));
      }
    }
  } while (index < LINE_SIZE);
}

/*
 * Sets new play speed.
 */
void set_speed(uint8_t value)
{
  if (value)
  {
    uint8_t speed = (value / 6);
    if (!speed) speed++;
    g_speed       = (value - speed) + 1;
    g_speed_count = 0;
  }
}

/*
 * Handles note slide for all channels.
 */
void handle_slide(void)
{
  for (uint8_t i = 0; i < NR_OF_FM_CHANNELS; i++)
  {
    if (g_channel_data[i].slide_data.type != SLIDE_TYPE_OFF)
    {
      uint16_t frequency =
          g_channel_data[i].frequency.low + (256 * g_channel_data[i].frequency.high);

      if (g_channel_data[i].slide_data.type == SLIDE_TYPE_UP)
      {
        frequency += g_channel_data[i].slide_data.value;

        if (g_channel_data[i].slide_data.remainder)
        {
          g_channel_data[i].slide_data.remainder--;
          frequency++;
        }
      }
      else if (g_channel_data[i].slide_data.type == SLIDE_TYPE_DOWN)
      {
        frequency -= g_channel_data[i].slide_data.value;

        if (g_channel_data[i].slide_data.remainder)
        {
          g_channel_data[i].slide_data.remainder--;
          frequency--;
        }
      }

      g_channel_data[i].frequency.low  = frequency & 0xFF;
      g_channel_data[i].frequency.high = (frequency >> 8);

      frequency &= 0x01FF;
      if (frequency < 0xAD)
      {
        frequency = 0xAD - frequency;
        frequency = 0x015A - frequency;

        uint8_t high = ((g_channel_data[i].frequency.high >> 1) - 1) & 0x07;
        high         = (high << 1) + (frequency >> 8);

        g_channel_data[i].frequency.low  = frequency & 0xFF;
        g_channel_data[i].frequency.high = (g_channel_data[i].frequency.high & 0x10) + high;
      }
      else if (frequency > 0x015A)
      {
        frequency -= 0x15B;
        frequency += 0xAD;

        uint8_t high = ((g_channel_data[i].frequency.high >> 1) + 1) & 0x07;
        high         = (high << 1) + (frequency >> 8);

        g_channel_data[i].frequency.low  = frequency & 0xFF;
        g_channel_data[i].frequency.high = (g_channel_data[i].frequency.high & 0x10) + high;
      }
    }
  }
}

/*
 * Updates the instruments and frequencies for all channels.
 */
void update_registers(void)
{
  // Check for which channel to change the instrument
  for (uint8_t i = 0; i < NR_OF_FM_CHANNELS; i++)
  {
    if (g_channel_data[i].instrument_data.update)
    {
      g_channel_data[i].instrument_data.update = false;
      activate_instrument(i);
    }
  }

  // Write new values to the channel frequency registers
  for (uint8_t i = 0; i < NR_OF_FM_CHANNELS; i++)
  {
    uint16_t frequency = g_channel_data[i].frequency.low + (256 * g_channel_data[i].frequency.high);

    if (g_channel_data[i].pitch_value > 0x07)
      frequency -= g_channel_data[i].pitch_value & 0x07;
    else
      frequency += g_channel_data[i].pitch_value & 0x07;

    g_channel_data[i].flip_data.counter++;
    if (g_channel_data[i].flip_data.counter & 0x04)
    {
      if (g_channel_data[i].flip_data.value > 0x07)
        frequency -= g_channel_data[i].flip_data.value & 0x07;
      else
        frequency += g_channel_data[i].flip_data.value & 0x07;
    }

    OPLL_WRITE(OPLL_REG_FNUM_LOW(i), frequency & 0xFF);
    OPLL_WRITE(OPLL_REG_KEYON_BLOCK(i), (frequency >> 8));
  }
}

/*
 * Activates an instrument.
 */
void activate_instrument(uint8_t channel)
{
  uint8_t instrument = g_channel_data[channel].instrument_data.instrument;
  uint8_t volume     = OPLL_VOLUME_MASK - g_channel_data[channel].instrument_data.volume;

  // If it is a custom instrument, update all user tone registers
  if (instrument == 0)
  {
    for (uint8_t i = 0; i < INSTRUMENT_LENGTH; i++)
      OPLL_WRITE(i, g_original_instrument[i]);

    OPLL_WRITE(OPLL_REG_INST_VOLUME(channel), volume);
  }
  else
  {
    OPLL_WRITE(OPLL_REG_INST_VOLUME(channel), (instrument << 4) + volume);
  }
}

/*
 * Sets the data of an instrument on a channel.
 */
void set_instrument_data(uint8_t channel, uint8_t instrument)
{
  if (instrument == 0 || instrument > NR_OF_INSTRUMENT_VOLUMES) return;

  // Custom instruments follow the built in voice patches
  if (instrument > NR_OF_VOICE_PATCHES &&
      (uint8_t) (instrument - (NR_OF_VOICE_PATCHES + 1)) >= NR_OF_CUSTOM_INSTRUMENTS)
    return;

  g_channel_data[channel].instrument_data.update = true;
  note_off(channel);

  g_channel_data[channel].instrument_data.volume =
      g_pro_header.instrument_volumes[instrument - 1] & 0x0F;

  if (instrument > NR_OF_VOICE_PATCHES)
  {
    // Custom instrument: copy the user tone definition
    g_channel_data[channel].instrument_data.instrument = 0;

    instrument -= (NR_OF_VOICE_PATCHES + 1);
    for (uint8_t i = 0; i < INSTRUMENT_LENGTH; i++)
      g_original_instrument[i] = g_pro_header.original_instruments[instrument][i];

    // The user tone is shared, so refresh every channel that uses it
    flag_custom_instrument_update();
  }
  else
  {
    g_channel_data[channel].instrument_data.instrument = instrument;
  }
}

/*
 * The OPLL has a single user tone, so when its definition changes, all
 * channels that use it must have their registers rewritten.
 */
void flag_custom_instrument_update(void)
{
  for (uint8_t i = 0; i < NR_OF_FM_CHANNELS; i++)
  {
    if (g_channel_data[i].instrument_data.instrument == 0)
      g_channel_data[i].instrument_data.update = true;
  }
}

/*
 * Updates the FM drums volumes.
 */
void set_drum_volumes(uint8_t volume)
{
  volume &= 0x0F;

  OPLL_WRITE(OPLL_REG_RHYTHM_MODE, 0x00);

  uint8_t value = ~(((volume << 4) & 0xF0) | volume);
  OPLL_WRITE(OPLL_REG_INST_VOLUME(OPLL_RHYTHM_BASSDRUM), value);
  OPLL_WRITE(OPLL_REG_INST_VOLUME(OPLL_RHYTHM_SNARE_TOMTOM), value);
  OPLL_WRITE(OPLL_REG_INST_VOLUME(OPLL_RHYTHM_CYMBAL_HIHAT), value);
}

/*
 * Updates the FM drums frequencies.
 */
void set_drum_frequencies(void)
{
  for (uint8_t i = 0; i < 2 * NR_OF_DRUM_CHANNELS; i++)
  {
    OPLL_WRITE(g_music_freq_registers[i + (2 * NR_OF_FM_CHANNELS)],
               g_pro_header.drum_frequencies[i]);
  }
}

/*
 * Delegates data to the correct function.
 */
void play_data(uint8_t channel, uint8_t data)
{
  if (data <= NOTE_ON)
    note_on(channel, data);
  else if (data < NOTE_OFF)
    change_instrument(channel, data - (INSTRUMENT_CHANGE - 1));
  else if (data == NOTE_OFF)
    note_off(channel);
  else if (data < RELEASE)
    slide_up(channel, data & 0x0F);
  else if (data == RELEASE)
    release(channel);
  else if (data < VOLUME_CHANGE)
    slide_down(channel, data & 0x0F);
  else if (data < FLIP)
    change_volume(channel, data & 0x0F);
  else if (data < PITCH)
    flip(channel, data & 0x0F);
  else
    pitch(channel, data & 0x0F);
}

/*
 * Plays FM drums.
 */
void play_drums(uint8_t data)
{
  OPLL_WRITE(OPLL_REG_RHYTHM_MODE, 0x00);
  OPLL_WRITE(OPLL_REG_RHYTHM_MODE, g_drums_table[data - 1]);
}

/*
 * Stop playing a note on a channel.
 */
void stop_note(uint8_t channel)
{
  note_off(channel);
  OPLL_WRITE(OPLL_REG_KEYON_BLOCK(channel), g_channel_data[channel].frequency.high);
}

/*
 * Activates a note on on a channel.
 */
void note_on(uint8_t channel, uint8_t note)
{
  stop_note(channel);

  int16_t n = (int16_t) (note - 1) + (int8_t) g_transpose;

  while (n < 0)
    n += 12;
  while (n >= NOTE_ON)
    n -= 12;

  note = (uint8_t) n;

  g_channel_data[channel].note           = note;
  g_channel_data[channel].frequency.low  = g_frequency_table[note].low;
  g_channel_data[channel].frequency.high = g_frequency_table[note].high | OPLL_KEYON_BIT;
}

void note_off(uint8_t channel)
{
  g_channel_data[channel].frequency.high &= OPLL_KEYOFF_MASK;
}

/*
 * Releases a note on a channel.
 */
void release(uint8_t channel)
{
  g_channel_data[channel].frequency.high &= OPLL_KEYOFF_MASK;
  g_channel_data[channel].frequency.high |= OPLL_SUSTAIN_BIT;
}

/*
 * Changes the volume of a channel.
 */
void change_volume(uint8_t channel, uint8_t value)
{
  g_channel_data[channel].instrument_data.update = true;
  g_channel_data[channel].instrument_data.volume = value;
}

/*
 * Changes the instrument for a channel.
 */
void change_instrument(uint8_t channel, uint8_t value)
{
  stop_note(channel);
  set_instrument_data(channel, value);
}

/*
 * Slides up a note on a channel.
 */
void slide_up(uint8_t channel, uint8_t value)
{
  g_channel_data[channel].slide_data.type = SLIDE_TYPE_UP;

  uint8_t note     = g_channel_data[channel].note;
  uint8_t new_note = (note + value < NOTE_ON) ? note + value : NOTE_ON - 1;

  uint16_t frequency = g_frequency_table[note].low + (256 * g_frequency_table[note].high);
  uint16_t new_frequency =
      g_frequency_table[new_note].low + (256 * g_frequency_table[new_note].high);
  uint16_t delta = new_frequency - frequency;

  uint8_t octave_offset =
      (g_frequency_table[new_note].high >> 1) - (g_frequency_table[note].high >> 1);

  delta -= (octave_offset * 0x0153);

  g_channel_data[channel].slide_data.value     = delta / g_speed;
  g_channel_data[channel].slide_data.remainder = delta % g_speed;

  g_channel_data[channel].note = new_note;
}

/*
 * Slides down a note on a channel.
 */
void slide_down(uint8_t channel, uint8_t value)
{
  g_channel_data[channel].slide_data.type = SLIDE_TYPE_DOWN;

  uint8_t note     = g_channel_data[channel].note;
  uint8_t new_note = (note > value) ? note - value : 0;

  uint16_t frequency = g_frequency_table[note].low + (256 * g_frequency_table[note].high);
  uint16_t new_frequency =
      g_frequency_table[new_note].low + (256 * g_frequency_table[new_note].high);
  uint16_t delta = frequency - new_frequency;

  uint8_t octave_offset =
      (g_frequency_table[note].high >> 1) - (g_frequency_table[new_note].high >> 1);

  delta -= (octave_offset * 0x0153);

  g_channel_data[channel].slide_data.value     = delta / g_speed;
  g_channel_data[channel].slide_data.remainder = delta % g_speed;

  g_channel_data[channel].note = new_note;
}

/*
 * Flips a note on a channel.
 */
void flip(uint8_t channel, uint8_t value)
{
  g_channel_data[channel].flip_data.value = value;
}

/*
 * Updates the pitch of a note on a channel.
 */
void pitch(uint8_t channel, uint8_t value)
{
  g_channel_data[channel].pitch_value = value;
}