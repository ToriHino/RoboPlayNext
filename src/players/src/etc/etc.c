/*
 * ETC: Sam Coupe E-Tracker compiled player implementation for RoboPlay
 */

#include <string.h>

#include "player_interface.h"
#include "etc.h"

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
  return "Sam Coupe E-Tracker Compiled player V1.2 by RoboSoft";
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
  return "-";
}

/* =========================================================
 * Player interface: get_subsongs
 *
 * Returns the number of subsongs in the currently loaded file.
 * Note: This format does not support subsongs, so this function
 *  returns a fixed value of 0.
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
  // Fixed replay rate of 50Hz
  return ETC_REFRESH_RATE_HZ;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified ETC file
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(char *const file_name)
{
  g_player_interface->use_audio_type(AUDIO_TYPE_SAA1099);

  g_player_interface->file_open(file_name);

  g_file_data = SONG_BASE;
  g_player_interface->file_read_to_segment(0, SONG_DATA_SIZE);

  g_header = (ETC_HEADER *) g_file_data;
  if (strncmp("ETracker (C) BY ESI.", g_header->signature, ETC_SIGNATURE_LENGTH))
  {
    // Some files include the original player before the module data.
    g_player_interface->file_seek(ETC_INCLUDED_PLAYER_SIZE, FILE_SEEK_START);
    g_player_interface->file_read(g_file_data, SONG_DATA_SIZE - ETC_INCLUDED_PLAYER_SIZE);
    g_player_interface->file_close();

    g_header = (ETC_HEADER *) g_file_data;
    if (strncmp("ETracker (C) BY ESI.", g_header->signature, ETC_SIGNATURE_LENGTH)) return false;
  }
  else
    g_player_interface->file_close();

  g_patterns  = &g_file_data[g_header->patterns_offset];
  g_samples   = &g_file_data[g_header->samples_offset];
  g_ornaments = &g_file_data[g_header->ornaments_offset];

  g_default_volume_marker = g_file_data[g_header->samples_volume_decode_table];
  g_volume_table = (ETC_VOLUME_TABLE_ENTRY *) (&g_file_data[g_header->samples_volume_decode_table +
                                                            ETC_VOLUME_TABLE_MARKER_SIZE]);

  return true;
}

/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(int8_t subsong)
{
  // No subsongs in this format
  subsong;

  g_tune_delay = DEFAULT_TUNE_DELAY;
  g_delay      = 1;

  g_envelope_generator_0 = g_envelopes[0];
  g_envelope_generator_1 = g_envelopes[0];

  g_noise_0 = 0;
  g_noise_1 = 0;

  g_extended_noise_0 = 0;
  g_extended_noise_1 = 0;

  g_song_position = &g_file_data[g_header->positions_offset];

  for (uint8_t i = 0; i < NR_OF_REGISTERS; i++)
    g_out_values[i] = 0;

  g_loop_position = &g_file_data[g_header->positions_offset];
  g_transposition = 0;
  update_song_position();

  for (uint8_t i = 0; i < NR_OF_CHANNELS; i++)
  {
    g_channel_data[i].instrument      = (uint8_t *) g_instrument_none;
    g_channel_data[i].instrument_loop = (uint8_t *) g_instrument_none;
    g_channel_data[i].ornament        = (uint8_t *) g_ornament_none;
    g_channel_data[i].ornament_loop   = (uint8_t *) g_ornament_none;

    g_channel_data[i].note           = 0;
    g_channel_data[i].ornament_note  = 0;
    g_channel_data[i].tone_deviation = 0;

    g_channel_data[i].amplitude      = 0;
    g_channel_data[i].tone_frequency = 0;
    g_channel_data[i].octave         = 0;

    g_channel_data[i].frequency_enable = false;
    g_channel_data[i].noise_enable     = false;

    g_channel_data[i].instrument_start = (uint8_t *) g_instrument_none;
    g_channel_data[i].ornament_start   = (uint8_t *) g_ornament_none;

    g_channel_data[i].delay_next_note       = 0;
    g_channel_data[i].delay_next_ornament   = 1;
    g_channel_data[i].delay_next_instrument = 1;
    g_channel_data[i].delay_next_volume     = 1;

    g_channel_data[i].instrument_inversion = false;
    g_channel_data[i].volume_reduction     = 0;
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
  // Update the SAA1099 registers with the current output values
  for (uint8_t i = 0; i < NR_OF_REGISTERS; i++)
  {
    g_player_interface->write_saa1099_register(i, g_out_values[i]);
  }

  // Decrement the global delay counter and process channel commands when it reaches zero
  if (--g_delay == 0)
  {
    g_delay = g_tune_delay;

    // Consume commands until each channel reaches its next note delay.
    for (uint8_t i = 0; i < NR_OF_CHANNELS; i++)
    {
      if (!g_channel_data[i].delay_next_note--)
        while (!get_note(i))
          ;
    }
  }

  // Update each channel's output values based on its current state
  for (uint8_t i = 0; i < NR_OF_CHANNELS; i++)
  {
    update_channel(i);
  }

  // Pack the channel states into the SAA1099 output registers
  for (uint8_t i = 0; i < NR_OF_CHANNELS; i++)
  {
    // Pack the six channel states into the SAA1099 amplitude, tone,
    // octave, enable, noise, and envelope registers.
    g_out_values[SAA1099_AMP_CHANNEL(i)]  = g_channel_data[i].amplitude;
    g_out_values[SAA1099_FREQ_CHANNEL(i)] = g_channel_data[i].tone_frequency;

    if ((i & SAA1099_OCTAVE_CHANNEL_MASK) == 0)
    {
      g_out_values[SAA1099_OCT_1_0 + (i >> SAA1099_OCTAVE_CHANNEL_SHIFT)] =
          g_channel_data[i].octave;
    }
    else
    {
      g_out_values[SAA1099_OCT_1_0 + (i >> SAA1099_OCTAVE_CHANNEL_SHIFT)] +=
          (g_channel_data[i].octave << SAA1099_OCTAVE_PAIR_SHIFT);
    }

    g_out_values[SAA1099_FREQ_ENABLE] <<= ETC_REGISTER_ENABLE_SHIFT;
    if (g_channel_data[NR_OF_CHANNELS - 1 - i].frequency_enable)
      g_out_values[SAA1099_FREQ_ENABLE]++;

    g_out_values[SAA1099_NOISE_ENABLE] <<= ETC_REGISTER_ENABLE_SHIFT;
    if (g_channel_data[NR_OF_CHANNELS - 1 - i].noise_enable) g_out_values[SAA1099_NOISE_ENABLE]++;

    g_out_values[SAA1099_NOISE_GENERATOR_0] =
        g_noise_0 | g_noise_1 | g_extended_noise_0 | g_extended_noise_1;

    g_out_values[SAA1099_ENVELOPE_GENERATOR_0] = g_envelope_generator_0;
    g_out_values[SAA1099_ENVELOPE_GENERATOR_1] = g_envelope_generator_1;
  }

  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */

/*
 * Selects an instrument stream and restarts ornament and volume timing.
 */
void set_instrument(uint8_t channel, uint8_t *instrument)
{
  g_channel_data[channel].instrument = instrument;
  set_ornament(channel, g_channel_data[channel].ornament_start);
}

/*
 * Selects an ornament stream and restarts its timing and dependent clocks.
 */
void set_ornament(uint8_t channel, uint8_t *ornament)
{
  g_channel_data[channel].ornament = ornament;

  g_channel_data[channel].delay_next_ornament   = 1;
  g_channel_data[channel].delay_next_instrument = 1;
  g_channel_data[channel].delay_next_volume     = 1;
}

/*
 * Advances the position list, applying loop and transposition commands until
 * the next pattern is selected, then assigns its track to all six channels.
 */
void update_song_position(void)
{
  bool pattern_found = false;
  do
  {
    g_value = *g_song_position++;

    if (g_value == ETC_SONG_LOOP_MARKER)
      g_song_position = g_loop_position;
    else if (g_value == ETC_SONG_LOOP_POSITION_MARKER)
      g_loop_position = g_song_position;
    else if (g_value >= ETC_SONG_TRANSPOSE_COMMAND)
      g_transposition = g_value - ETC_SONG_TRANSPOSE_COMMAND;
    else
    {
      uint16_t *track = &g_patterns[(g_value / ETC_CHANNELS_PER_PATTERN) * NR_OF_CHANNELS];
      for (uint8_t i = 0; i < NR_OF_CHANNELS; i++)
      {
        g_channel_data[i].track = SONG_BASE + *track++;
      }
      pattern_found = true;
    }
  } while (!pattern_found);
}

/*
 * Advances a channel's instrument, ornament, and volume streams, then
 * calculates the SAA1099 octave and tone period for its current note.
 */
void update_channel(uint8_t channel)
{
  g_current_channel      = channel;
  g_current_channel_data = &g_channel_data[channel];

  if (!--g_current_channel_data->delay_next_instrument) handle_instrument();

  if (!--g_current_channel_data->delay_next_ornament) handle_ornament();

  if (!--g_current_channel_data->delay_next_volume) handle_volume();

  uint16_t note = g_current_channel_data->note + g_current_channel_data->ornament_note;

  if (note != ETC_NOTE_SILENCE)
  {
    note += g_transposition;
    if (note >= ETC_NOTE_VALUE_WRAP) note -= ETC_NOTE_TRANSPOSE_WRAP;
  }

  uint16_t instrument_pitch = g_div12[note] << ETC_INSTRUMENT_OCTAVE_SHIFT;
  instrument_pitch += g_note_frequencies[g_mod12[note]];
  instrument_pitch += g_channel_data[channel].tone_deviation;
  instrument_pitch &= ETC_TONE_PERIOD_MASK;

  g_current_channel_data->octave         = instrument_pitch >> ETC_INSTRUMENT_OCTAVE_SHIFT;
  g_current_channel_data->tone_frequency = instrument_pitch & ETC_TONE_FREQUENCY_MASK;
}

/*
 * Reads the next instrument item, processing loop markers and delays before
 * updating tone deviation, noise selection, and tone/noise enable flags.
 */
void handle_instrument(void)
{
  uint8_t delay_next_instrument = 1;
  bool    loop_or_delay         = false;

  do
  {
    g_value = *g_current_channel_data->instrument++;

    loop_or_delay = (g_value & ETC_INSTRUMENT_DELAY_FLAG) == 0;
    if (loop_or_delay)
    {
      if (g_value == ETC_INSTRUMENT_LOOP_START_MARKER)
        g_current_channel_data->instrument_loop = g_current_channel_data->instrument;
      else if (g_value == ETC_INSTRUMENT_LOOP_MARKER)
        g_current_channel_data->instrument = g_current_channel_data->instrument_loop;
      else
        delay_next_instrument = ETC_INSTRUMENT_DELAY_BASE + (g_value >> ETC_INSTRUMENT_DELAY_SHIFT);
    }
  } while (loop_or_delay);

  g_current_channel_data->delay_next_instrument = delay_next_instrument;
  if (delay_next_instrument == 0) g_current_channel_data->delay_next_instrument++;

  g_current_channel_data->frequency_enable = ((g_value & ETC_INSTRUMENT_TONE_ENABLE) != 0);
  g_current_channel_data->noise_enable     = ((g_value & ETC_INSTRUMENT_NOISE_ENABLE) != 0);

  if (g_current_channel < ETC_CHANNELS_PER_PATTERN)
    g_noise_0 = g_value >> ETC_INSTRUMENT_NOISE_SHIFT;
  else
    g_noise_1 = (g_value >> ETC_INSTRUMENT_NOISE_SHIFT) << ETC_INSTRUMENT_NOISE_GROUP_SHIFT;

  g_current_channel_data->tone_deviation =
      ((g_value & ETC_INSTRUMENT_TONE_DEVIATION_MASK) >> ETC_INSTRUMENT_TONE_DEVIATION_SHIFT)
      << ETC_INSTRUMENT_OCTAVE_SHIFT;
  g_current_channel_data->tone_deviation += *g_current_channel_data->instrument++;
}

/*
 * Reads the next ornament item, processing loop markers and delay commands
 * before updating the channel's ornament note.
 */
void handle_ornament(void)
{
  bool    loop_or_delay       = false;
  uint8_t delay_next_ornament = 1;

  do
  {
    g_value = *g_current_channel_data->ornament++;

    loop_or_delay = (g_value >= ETC_ORNAMENT_CONTROL_THRESHOLD);
    if (loop_or_delay)
    {
      if (g_value == ETC_ORNAMENT_LOOP_MARKER)
        g_current_channel_data->ornament = g_current_channel_data->ornament_loop;
      else if (g_value == ETC_ORNAMENT_LOOP_START_MARKER)
        g_current_channel_data->ornament_loop = g_current_channel_data->ornament;
      else
        delay_next_ornament = g_value - ETC_ORNAMENT_CONTROL_THRESHOLD;
    }
  } while (loop_or_delay);

  g_current_channel_data->delay_next_ornament = delay_next_ornament;
  if (delay_next_ornament == 0) g_current_channel_data->delay_next_ornament++;

  g_current_channel_data->ornament_note = g_value;
}

/*
 * Reads a volume item or decode-table entry, applies per-channel reduction,
 * and preserves the instrument's left/right inversion setting.
 */
void handle_volume(void)
{
  g_value = *g_current_channel_data->instrument++;

  if (g_value == g_default_volume_marker)
  {
    g_current_channel_data->delay_next_volume = *g_current_channel_data->instrument++;
    g_current_channel_data->amplitude         = *g_current_channel_data->instrument++;
  }
  else
  {
    uint8_t index = 0;
    while (g_volume_table[index].code)
    {
      if (g_volume_table[index].code == g_value)
      {
        g_current_channel_data->delay_next_volume = g_volume_table[index].delay;
        g_current_channel_data->amplitude         = *g_current_channel_data->instrument++;
        break;
      }
      index++;
    }
    if (!g_value == g_volume_table[index].code)
    {
      g_current_channel_data->delay_next_volume = 1;
      g_current_channel_data->amplitude         = g_value;
    }
  }

  uint8_t left = g_current_channel_data->amplitude & SAA1099_AMP_LEVEL_MASK;
  uint8_t right =
      (g_current_channel_data->amplitude >> ETC_VOLUME_RIGHT_SHIFT) & SAA1099_AMP_LEVEL_MASK;

  if (left > g_current_channel_data->volume_reduction)
    left -= g_current_channel_data->volume_reduction;
  else
    left = 0;

  if (right > g_current_channel_data->volume_reduction)
    right -= g_current_channel_data->volume_reduction;
  else
    right = 0;

  if (g_current_channel_data->instrument_inversion)
    g_current_channel_data->amplitude = right + (left << ETC_VOLUME_LEFT_SHIFT);
  else
    g_current_channel_data->amplitude = (right << ETC_VOLUME_RIGHT_SHIFT) + left;
}

/*
 * Decodes commands from a channel track until its next note delay or end
 * marker. Returns false when an end-of-track command advances the song list.
 */
bool get_note(uint8_t channel)
{
  bool result = true;

  bool wait_for_next_note = false;
  do
  {
    g_value = *g_channel_data[channel].track++;

    if (g_value >= DELAY_NEXT_NOTE)
    {
      cmd_set_delay_next_note(channel, g_value - DELAY_NEXT_NOTE);
      wait_for_next_note = true;
    }
    else if (g_value >= SET_NOTE)
    {
      cmd_set_note(channel, g_value - SET_NOTE);
    }
    else if (g_value >= SET_INSTRUMENT)
    {
      cmd_set_instrument(channel, g_value - SET_INSTRUMENT);
    }
    else if (g_value >= END_OF_TRACK)
    {
      cmd_end_of_track();
      result             = false;
      wait_for_next_note = true;
    }
    else if (g_value >= STOP_SOUND)
    {
      cmd_stop_sound(channel);
    }
    else if (g_value >= SET_ORNAMENT)
    {
      cmd_set_ornament(channel, g_value - SET_ORNAMENT);
    }
    else if (g_value >= INSTRUMENT_INVERSION)
    {
      cmd_instrument_inversion(channel, g_value - INSTRUMENT_INVERSION);
    }
    else if (g_value >= ENVELOPE)
    {
      cmd_envelope(channel, g_value - ENVELOPE);
    }
    else if (g_value >= VOLUME_REDUCTION)
    {
      cmd_volume_reduction(channel, g_value - VOLUME_REDUCTION);
    }
    else if (g_value >= EXTENDED_NOISE)
    {
      cmd_extended_noise(channel, g_value - EXTENDED_NOISE);
    }
    else
    {
      cmd_tune_delay(g_value);
    }
  } while (!wait_for_next_note);

  return result;
}

/*
 * Sets the number of sequencer ticks before this channel's next note.
 */
void cmd_set_delay_next_note(uint8_t channel, uint8_t delay)
{
  g_channel_data[channel].delay_next_note = delay;
}

/*
 * Sets the channel note and restarts its currently selected instrument.
 */
void cmd_set_note(uint8_t channel, uint8_t note)
{
  g_channel_data[channel].note = note;
  set_instrument(channel, g_channel_data[channel].instrument_start);
}

/*
 * Selects a sample-table instrument and resets its instrument-loop cursor.
 */
void cmd_set_instrument(uint8_t channel, uint8_t instrument_index)
{
  uint16_t *instrument                     = &g_samples[instrument_index];
  g_channel_data[channel].instrument_start = (uint8_t *) (SONG_BASE + *instrument);
  g_channel_data[channel].instrument_loop  = (uint8_t *) g_instrument_none;

  set_instrument(channel, g_channel_data[channel].instrument_start);
}

/*
 * Advances the song position list after an end-of-track command.
 */
void cmd_end_of_track(void)
{
  update_song_position();
}

/*
 * Replaces the active instrument with the silent instrument stream.
 */
void cmd_stop_sound(uint8_t channel)
{
  set_instrument(channel, g_instrument_none);
}

/*
 * Selects an ornament-table entry and resets its ornament-loop cursor.
 */
void cmd_set_ornament(uint8_t channel, uint8_t ornament_index)
{
  uint16_t *ornament = &g_ornaments[ornament_index];

  g_channel_data[channel].ornament_start = (uint8_t *) (SONG_BASE + *ornament);
  g_channel_data[channel].ornament_loop  = (uint8_t *) g_ornament_none;

  set_ornament(channel, g_channel_data[channel].ornament_start);
}

/*
 * Enables or disables left/right amplitude inversion for a channel.
 */
void cmd_instrument_inversion(uint8_t channel, uint8_t inversion)
{
  g_channel_data[channel].instrument_inversion = (inversion != 0);
}

/*
 * Selects the envelope generator assigned to the channel's SAA1099 group.
 */
void cmd_envelope(uint8_t channel, uint8_t envelope)
{
  if (channel < ETC_CHANNELS_PER_PATTERN)
    g_envelope_generator_0 = g_envelopes[envelope];
  else
    g_envelope_generator_1 = g_envelopes[envelope];
}

/*
 * Sets the amount subtracted from both channel output levels.
 */
void cmd_volume_reduction(uint8_t channel, uint8_t reduction)
{
  g_channel_data[channel].volume_reduction = reduction;
}

/*
 * Enables or disables variable noise for the channel's three-channel group.
 */
void cmd_extended_noise(uint8_t channel, uint8_t extended_noise)
{
  if (channel < ETC_CHANNELS_PER_PATTERN)
  {
    g_extended_noise_0 = (extended_noise) ? SAA1099_NOISE_0_VARIABLE : 0;
  }
  else
  {
    g_extended_noise_1 = (extended_noise) ? SAA1099_NOISE_1_VARIABLE : 0;
  }
}

/*
 * Sets the global tune delay, stored one greater than the track command.
 */
void cmd_tune_delay(uint8_t delay)
{
  g_tune_delay = delay + 1;
}