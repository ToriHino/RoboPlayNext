/*
 * HSC: AdLib Composer player implementation for RoboPlay
 */

#include <string.h>

#include "player_interface.h"
#include "hsc.h"

/* =========================================================
 * RoboPlay player interface
 * ========================================================= */

/* =========================================================
 * Player interface: get_player_info
 *
 * Return a short string identifying this player implementation.
 * ========================================================= */
const char* get_player_info(void)
{
  return "HSC AdLib Composer player V1.0 by RoboSoft";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
const char* get_song_title(void)
{
  return "-";
}

/* =========================================================
 * Player interface: get_song_author
 *
 * Return the author of the currently loaded song.
 * ========================================================= */
const char* get_song_author(void)
{
  return "-";
}

/* =========================================================
 * Player interface: get_song_description
 *
 * Return additional description of the currently loaded song.
 * ========================================================= */
const char* get_song_description(void)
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
  /* Fixed replay rate of 18.2 Hz */
  return 18.2;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified HSC file
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(char *const file_name)
{  
  g_player_interface->use_audio_type(AUDIO_TYPE_OPL2);

  g_player_interface->file_open(file_name);

  // Read and convert instrument data to the representation used by the player
  g_player_interface->file_read(g_instruments, NUMBER_OF_INSTRUMENTS * INSTRUMENT_SIZE);
  for(uint8_t i = 0; i < NUMBER_OF_INSTRUMENTS; i++)
  {
    g_instruments[i][2] ^= (g_instruments[i][2] & 0x40) << 1;
    g_instruments[i][3] ^= (g_instruments[i][3] & 0x40) << 1;
    g_instruments[i][11] >>= 4;
  }

  // Read the sequence of patterns used by the song
  g_player_interface->file_read(g_tracklist, TRACKLIST_SIZE);

  // Read complete patterns into mapper segments
  uint16_t  bytes_read = 0;
  uint16_t  bytes_left = SONG_DATA_SIZE;
  uint16_t  destination = 0;
  uint8_t   total_patterns = 0;

  uint8_t segment_nr = g_player_interface->memory_get_initial_segment();
  g_player_interface->memory_activate_segment(segment_nr);
  do
  {
    // Read pattern data into the currently selected mapper segment
    bytes_read = g_player_interface->file_read_to_segment(destination, PATTERN_SIZE);

    if(bytes_read == PATTERN_SIZE)
    {
      g_patterns[total_patterns].segment = segment_nr;
      g_patterns[total_patterns].data    = (HSC_NOTE *)(SONG_BASE_ADDRESS + destination);

      destination += PATTERN_SIZE;
      total_patterns++;

      bytes_left -= bytes_read;
      if(bytes_left < PATTERN_SIZE)
      {
        // Continue in a new segment when the current segment has no room
        destination = 0;
        bytes_left = SONG_DATA_SIZE;
        segment_nr = g_player_interface->memory_allocate_segment();
        g_player_interface->memory_activate_segment(segment_nr);
      }
    }
  } while (bytes_read == PATTERN_SIZE);
  
  // Replace track entries that refer to patterns outside the loaded data
  for(uint8_t i = 0; i < TRACKLIST_SIZE; i++)
  {
    if((g_tracklist[i] & 0x7f) > 0x31 || (g_tracklist[i] & 0x7f) >= total_patterns)
      g_tracklist[i] = 0xff;
  }

  g_player_interface->file_close();

  // Return success after loading and validating the available pattern data
  return true;
}

/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(int8_t subsong)
{
  /* No subsongs in this format */
  subsong;

  // Reset song playback state
  g_pattern_position = 0;
  g_song_position    = 0;
  g_pattern_break    = false;
  g_speed            = 2;
  g_delay            = 1;
  g_song_end         = false;
  g_6_voice_mode     = false;
  g_bd               = 0x00;
  g_fade_in          = false;

  // Enable OPL2 waveform selection and use the standard note mode
  g_player_interface->write_opl_fm_register(OPL_REG_TEST, OPL_ENABLE_WAVE_SELECT);
  g_player_interface->write_opl_fm_register(OPL_REG_KBD_SPLIT, OPL_COMPOSITE_SINE_WAVE_MODE);

  // Load the initial instrument on each channel
  for(uint8_t i = 0; i < NUMBER_OF_CHANNELS; i++)
    set_instrument(i, i);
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
  g_delay--;
  if(g_delay)
    return !g_song_end;

  if(g_fade_in)
    g_fade_in--;

  // Resolve the current track entry, including end and pattern-jump markers
  uint8_t pattern_nr = g_tracklist[g_song_position];
  if(pattern_nr >= 0xb2)
  {
    g_song_end = true;
    g_song_position = 0;
    pattern_nr = g_tracklist[g_song_position];
  }
  else if(pattern_nr & 0x80) /* Goto pattern 'nr' */
  {
    g_song_position = g_tracklist[g_song_position] & 0x7f;
    g_pattern_position = 0;
    pattern_nr = g_tracklist[g_song_position];
    g_song_end = true;
  }

  // Select the segment containing this pattern before accessing its data
  g_player_interface->memory_activate_segment(g_patterns[pattern_nr].segment);
  HSC_NOTE* pattern = g_patterns[pattern_nr].data;
  uint16_t  pattern_offset = g_pattern_position * NUMBER_OF_CHANNELS;

  // Process one note/effect pair for every OPL channel
  for(uint8_t i =0; i < NUMBER_OF_CHANNELS; i++)
  {
    uint8_t note = pattern[pattern_offset].note;
    uint8_t effect = pattern[pattern_offset].effect;
    pattern_offset++;

    if(note & 0x80)
    {
      // High-bit note entries select an instrument instead of playing a note
      set_instrument(i, effect);
      continue;
    }

    handle_event(i, note, effect);

    if(g_fade_in)
      set_volume(i, g_fade_in * 2, g_fade_in * 2);

    if(!note)
      continue;

    // Convert the file's one-based note number to a zero-based semitone index
    note--;
    if((note == 0x7f - 1) || ((note / 12) & ~7))
    {
      // Stop the channel for a note-off or an out-of-range octave
      g_frequencies[i] &= ~OPL_KEYON_BIT;
      g_player_interface->write_opl_fm_register(OPL_REG_KEYON_BLOCK + i, g_frequencies[i]);
      continue;
    }

    play_note(i, note);
  }

  // Advance to the next row or pattern after processing this tick
  g_delay = g_speed;
  if(g_pattern_break)
  {
    g_pattern_position = 0;
    g_pattern_break = false;
    g_song_position++;
    g_song_position %= (TRACKLIST_SIZE - 1);
    if(!g_song_position)
      g_song_end = true;
  }
  else
  {
    g_pattern_position++;
    g_pattern_position &= (PATTERN_LENGTH - 1);
    if(!g_pattern_position)
    {
      g_song_position++;
      g_song_position %= (TRACKLIST_SIZE - 1);
      if(!g_song_position)
        g_song_end = true;
    }
  }

  return !g_song_end;
}

/* =========================================================
 * Support functions
 * ========================================================= */

/*
 * Applies the effect associated with a channel's current pattern entry.
 */
void handle_event(uint8_t channel, uint8_t note, uint8_t effect)
{
  uint8_t value = 0;

  uint8_t effect_operator = effect & 0x0f;
  uint8_t instrument = g_channels[channel].instrument;
  if(note)
    g_channels[channel].slide = 0;

  // The effect's high nibble selects the command; the low nibble is its value
  switch(effect & 0xf0)
  {
    case 0:
      switch(effect_operator)
      {
        case 1:
          g_pattern_break = true;
          break;
        case 3:
          // Start the fade-in at its maximum level
          g_fade_in = 31;
          break;
        case 5:
          // Enable OPL rhythm mode (six melodic channels)
          g_6_voice_mode = true;
          break;
        case 6:
          // Disable OPL rhythm mode (nine melodic channels)
          g_6_voice_mode = false;
      }
      break;
    case 0x20:
    case 0x10:
      // Apply an upward or downward pitch slide
      if(effect & 0x10)
      {
        g_channels[channel].frequency += effect_operator;
        g_channels[channel].slide += effect_operator;
      }
      else
      {
        g_channels[channel].frequency -= effect_operator;
        g_channels[channel].slide -= effect_operator;
      }
      if(!note)
        set_frequency(channel, g_channels[channel].frequency);
      break;
    case 0x50:
      // This effect has no playback action
      break;
    case 0x60:
      // Set channel feedback and stereo output
      value = (g_instruments[instrument][8] & OPL_CONNECTION_BIT) + (effect_operator << 1);
      g_player_interface->write_opl_fm_register(OPL_REG_FEEDBACK_CONNECTION + channel, value | OPL_VOICE_TO_LEFT);
      break;
    case 0xa0:
      // Set carrier volume while retaining the instrument's other operator bits
      value = effect_operator << 2; 
      g_player_interface->write_opl_fm_register(OPL_REG_KSL_LEVEL + 3 + OPL_OPERATOR_OFFSET[channel], value | (g_instruments[instrument][2] & ~OPL_TOTAL_LEVEL_MASK));
      break;
    case 0xb0:
      // Set modulator volume while retaining the instrument's other operator bits
      value = effect_operator << 2; 
      g_player_interface->write_opl_fm_register(OPL_REG_KSL_LEVEL + OPL_OPERATOR_OFFSET[channel], value | (g_instruments[instrument][3] & ~OPL_TOTAL_LEVEL_MASK));
      break;
    case 0xc0:
      // Set carrier volume and, for additive instruments, modulator volume
      value = effect_operator << 2;
      g_player_interface->write_opl_fm_register(OPL_REG_KSL_LEVEL + 3 + OPL_OPERATOR_OFFSET[channel], value | (g_instruments[instrument][2] & ~OPL_TOTAL_LEVEL_MASK));
      if(g_instruments[instrument][8] & OPL_CONNECTION_BIT)
        g_player_interface->write_opl_fm_register(OPL_REG_KSL_LEVEL + OPL_OPERATOR_OFFSET[channel], value | (g_instruments[instrument][3] & ~OPL_TOTAL_LEVEL_MASK));
      break;
    case 0xd0:
      // Jump to the requested track position and stop playback
      g_pattern_break = true;
      g_song_position = effect_operator;
      g_song_end = true;
      break;
    case 0xf0:
      // Update the tick speed and apply it to the current delay
      g_speed = effect_operator;
      g_delay = ++g_speed;
      break;
  }
}

/*
 * Calculates and starts a note on the specified OPL channel.
 */
void play_note(uint8_t channel, uint8_t note)
{
  uint8_t  octave = ((note / 12) << 2) & OPL_BLOCKNUM_MASK;
  uint16_t frequency = OPL_NOTE_FREQUENCIES[(note % 12) + 1] + g_instruments[g_channels[channel].instrument][11] + g_channels[channel].slide;

  g_channels[channel].frequency = frequency;
  
  if(!g_6_voice_mode || channel < 6)
    g_frequencies[channel] = octave | OPL_KEYON_BIT;
  else
    g_frequencies[channel] = octave;

  // Clear the key-on bit before writing the new frequency
  g_player_interface->write_opl_fm_register(OPL_REG_KEYON_BLOCK + channel, 0x00);
  set_frequency(channel, frequency);

  if(g_6_voice_mode)
  {
    // Trigger the matching OPL percussion voice for rhythm-mode channels
    switch(channel)
    {
      case 6:
        g_player_interface->write_opl_fm_register(OPL_REG_PERCUSSION, g_bd & ~OPL_BASSDRUM_ON);
        g_bd |= OPL_PERCUSSION_ENABLE | OPL_BASSDRUM_ON;
        break;
      case 7:
        g_player_interface->write_opl_fm_register(OPL_REG_PERCUSSION, g_bd & ~OPL_HIHAT_ON);
        g_bd |= OPL_PERCUSSION_ENABLE | OPL_HIHAT_ON;
        break;
      case 8:
        g_player_interface->write_opl_fm_register(OPL_REG_PERCUSSION, g_bd & ~OPL_CYMBAL_ON);
        g_bd |= OPL_PERCUSSION_ENABLE | OPL_CYMBAL_ON;
        break;
    }
    g_player_interface->write_opl_fm_register(OPL_REG_PERCUSSION, g_bd);
  }
}

/*
 * Writes a channel's frequency to the OPL low and high frequency registers.
 */
void set_frequency(uint8_t channel, uint16_t frequency)
{
  g_frequencies[channel] = (g_frequencies[channel] & ~OPL_FNUM_HIGH_MASK) | (frequency >> 8);

  g_player_interface->write_opl_fm_register(OPL_REG_FNUM_LOW + channel, frequency & 0xff);
  g_player_interface->write_opl_fm_register(OPL_REG_KEYON_BLOCK + channel, g_frequencies[channel]);
}

/*
 * Sets operator volumes while preserving the instrument's level settings.
 */
void set_volume(uint8_t channel, uint8_t volume_carrier, uint8_t volume_modulator)
{
  uint8_t *instrument = g_instruments[g_channels[channel].instrument];
  uint8_t  op         = OPL_OPERATOR_OFFSET[channel];

  // Apply the carrier level and update the modulator only for additive instruments
  g_player_interface->write_opl_fm_register(OPL_REG_KSL_LEVEL + 3 + op, volume_carrier | (instrument[2] & ~OPL_TOTAL_LEVEL_MASK));
  if(instrument[8] & OPL_CONNECTION_BIT)
    g_player_interface->write_opl_fm_register(OPL_REG_KSL_LEVEL + op, volume_modulator | (instrument[3] & ~OPL_TOTAL_LEVEL_MASK));
  else
    g_player_interface->write_opl_fm_register(OPL_REG_KSL_LEVEL + op, instrument[3]);
}

/*
 * Selects an instrument and writes its operator settings to the OPL.
 */
void set_instrument(uint8_t channel, uint8_t instrument_number)
{
  uint8_t *instrument = g_instruments[instrument_number];
  uint8_t  op         = OPL_OPERATOR_OFFSET[channel];

  g_channels[channel].instrument = instrument_number;
  g_player_interface->write_opl_fm_register(OPL_REG_KEYON_BLOCK + op, 0x00);

  g_player_interface->write_opl_fm_register(OPL_REG_FEEDBACK_CONNECTION + channel, instrument[8] | OPL_VOICE_TO_LEFT);
  // Write carrier and modulator operator parameters
  g_player_interface->write_opl_fm_register(OPL_REG_AM_VIB + 3 + op, instrument[0]);            /* Carrier */
  g_player_interface->write_opl_fm_register(OPL_REG_AM_VIB + op, instrument[1]);                /* Modulator */
  g_player_interface->write_opl_fm_register(OPL_REG_ATTACK_DECAY + 3 + op, instrument[4]);      /* Bits 0..3 = decay, 4..7 = attack */
  g_player_interface->write_opl_fm_register(OPL_REG_ATTACK_DECAY + op, instrument[5]);
  g_player_interface->write_opl_fm_register(OPL_REG_SUSTAIN_RELEASE + 3 + op, instrument[6]);   /* Bits 0..3 = release, 4..7 = sustain */
  g_player_interface->write_opl_fm_register(OPL_REG_SUSTAIN_RELEASE + op, instrument[7]);
  g_player_interface->write_opl_fm_register(OPL_REG_WAVE_SELECT + 3 + op, instrument[9]);       /* Bits 0..1 = waveform select */
  g_player_interface->write_opl_fm_register(OPL_REG_WAVE_SELECT + op, instrument[10]);

  set_volume( channel, instrument[2] & OPL_TOTAL_LEVEL_MASK, instrument[3] & OPL_TOTAL_LEVEL_MASK);
}
