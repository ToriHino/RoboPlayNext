/*
 * SBM: SCC Blaffer NT implementation for RoboPlay
 */

#include <string.h>

#include "player_interface.h"
#include "sbm.h"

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
    return "SCC Blaffer NT player V1.2 by RoboSoft";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
const char* get_song_title(void)
{
    return g_song_name;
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
 * Return an additional description of the currently loaded song.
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
    /* Fixed replay rate of 50Hz */
    return 50.0;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified SBM file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char* file_name)
{
    g_player_interface->file_open(file_name);

    // First check the signature of the file
    char signature[16];
    g_player_interface->file_read(&signature, sizeof(signature));
    if(strncmp(signature, "Blaf NT Song    ", sizeof(signature)))
    {
        g_player_interface->file_close();
        return false;
    }

    // Set used audio to SCC and PSG
    g_player_interface->use_audio_type(AUDIO_TYPE_SCC);
    g_player_interface->use_audio_type(AUDIO_TYPE_PSG);

    // Allocate a segment for the song data and read it in
    g_song_data_segment = g_player_interface->memory_get_initial_segment();
    g_player_interface->memory_activate_segment(g_song_data_segment);

    // Read the header
    g_sbm_header = (SBM_HEADER *)SONG_BASE_ADDRESS;
    g_player_interface->file_read(g_sbm_header, sizeof(SBM_HEADER));

    strncpy(g_song_name, g_sbm_header->song_name, SBM_SONG_NAME_LENGTH);
    g_song_name[SBM_SONG_NAME_LENGTH] = '\0';

    // Read the pattern data
    uint8_t number_of_patterns_stored;
    g_player_interface->file_read(&number_of_patterns_stored, sizeof(number_of_patterns_stored));

    for(uint8_t i = 0; i < number_of_patterns_stored; i++)
    {
        uint8_t *pattern_address;
        g_player_interface->file_read(&pattern_address, sizeof(pattern_address));
        g_player_interface->file_read(pattern_address, SBM_PATTERN_SIZE);
    }

    g_player_interface->file_close();

    // Determine the instrument kit name
    strcpy(g_instrument_kit_name, file_name);
    uint8_t found = strlen(g_instrument_kit_name) - 1;
    while(g_instrument_kit_name[found] != '\\' && g_instrument_kit_name[found] != ':' && found > 0) found--;
    if(found) found++;

    uint8_t i;
    for(i = 0; i < 8; i++)
    {
        if(g_sbm_header->instrument_kit_name[i] == ' ') break;
        g_instrument_kit_name[found + i] = g_sbm_header->instrument_kit_name[i];
    }
    g_instrument_kit_name[found + i++]='.';
    strncpy(&g_instrument_kit_name[found + i], g_sbm_header->instrument_kit_ext, 3);
    g_instrument_kit_name[found + i +3]='\0';

    // And load the instrument kit
    g_player_interface->file_open(g_instrument_kit_name);

    g_player_interface->file_read(&signature, sizeof(signature));
    if(strncmp(signature, "Blaf NT Ins Kit ", sizeof(signature)))
    {
        g_player_interface->file_close();
        return false;
    }

    g_instrument_segment = g_player_interface->memory_allocate_segment();
    g_player_interface->memory_activate_segment(g_instrument_segment);
 
    g_player_interface->file_read_to_segment(0, SONG_DATA_SIZE);
    g_player_interface->file_close();

    g_player_interface->memory_activate_segment(g_song_data_segment);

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

  g_song_patterns   = (SBM_PATTERN *)SBM_PATTERN_DATA;
  g_scc_instruments = (SBK_SCC_INSTRUMENT *)SBK_SCC_INSTRUMENTS;
  g_psg_instruments = (SBK_PSG_INSTRUMENT *)SBK_PSG_INSTRUMENTS;

  g_song_position = 255;
  g_last_position_done = false;
  g_song_row = SBM_NR_OF_ROWS - 1;

  g_song_tempo = SBM_MAX_TEMPO - g_sbm_header->tempo;
  g_tempo_counter = 0;

  g_psg_active = false;
  g_psg_max_volume = SBM_PSG_MAX_VOLUME;

  memset(&g_data_block, 0, sizeof(SBM_DATABLOCK));
  memset(&g_song_frequencies, 0, sizeof(g_song_frequencies));

  for(uint8_t i = 0; i < SBM_NR_OF_SCC_CHANNELS; i++)
      g_player_interface->set_scc_frequency(i, g_song_frequencies[i]);

  g_data_block.modulate_counter = 3;

  memcpy(g_data_block.last_instruments, g_sbm_header->instruments, SBM_NR_OF_SCC_CHANNELS - 1);
  memcpy(g_song_volumes, g_sbm_header->volumes, SBM_NR_OF_SCC_CHANNELS);
  memcpy(g_data_block.auto_volume_slide, g_sbm_header->auto_volume_slide, SBM_NR_OF_SCC_CHANNELS);
  memcpy(g_detune, g_sbm_header->detune, SBM_NR_OF_SCC_CHANNELS);

  g_player_interface->memory_activate_segment(g_instrument_segment);
  for(uint8_t i = 0; i < SBM_NR_OF_SCC_CHANNELS - 1; i++)
  {
    g_player_interface->set_scc_waveform(i, g_scc_instruments[g_data_block.last_instruments[i]].data);
  }

  g_player_interface->memory_activate_segment(g_song_data_segment);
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
  if(g_tempo_counter == 0)
  {
    g_tempo_counter = g_song_tempo;

    if(g_data_block.last_row_played || ++g_song_row == SBM_NR_OF_ROWS)
    {
      if(!new_position()) return false;
    }

    /* Clear pitch bend 2 data */
    for(uint8_t i = 0; i < SBM_NR_OF_SCC_CHANNELS; i++)
    {
      if(g_data_block.pitch[i].type == 2)
        g_data_block.pitch[i].active = false;
    }

    /* Get current row data */
    uint8_t pattern = g_sbm_header->patterns[g_song_position];
    g_row_data = &g_song_patterns[pattern].row[g_song_row];

    /* Check command channel */
    do_command_channel();

    /* Do all auto slides */
    do_auto_slides();

    /* Play new row */
    play_row();
  }
  else
  {
    g_tempo_counter--;
  }

  /* Out all volume slides */
  do_volume_slides();

  /* Pitch slide 1 and 2 */
  do_pitch_slides();

  /* Modulate */
  do_modulate();

  /* Out all volumes and frequencies to the SCC */
  for(uint8_t i = 0; i < SBM_NR_OF_SCC_CHANNELS; i++)
  {
    if(g_song_frequencies[i] != g_data_block.last_frequencies[i])
    {
      g_data_block.last_frequencies[i] = g_song_frequencies[i];
      g_player_interface->set_scc_frequency(i, g_song_frequencies[i]);
    }

    if(g_song_volumes[i] != g_data_block.last_volumes[i])
    {
      g_data_block.last_volumes[i] = g_song_volumes[i];
      g_player_interface->set_scc_volume(i, g_song_volumes[i]);
    }
  }

  /* Handle PSG */
  do_psg();

  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */

/*
 * Advance to new position
 */
bool new_position(void)
{
  g_data_block.last_row_played = false;
  g_song_row = 0;       

  if(g_last_position_done)
  {
    if(g_sbm_header->loop != 0) return false;
    g_last_position_done = false;
    g_song_position = g_sbm_header->loop_position - 1;
  }

  g_song_position++;
  if(g_song_position == g_sbm_header->last_position) g_last_position_done = true;

  return true;
}

/*
 * End of pattern
 */
void end_of_pattern(void)
{
  g_data_block.last_row_played = true;
}

void do_command_channel(void)
{
  if(g_row_data->command)
  {
    if(g_row_data->command < SBM_MAX_TEMPO) change_tempo(g_row_data->command);
    else if(g_row_data->command == SBM_END_OF_PATTERN) end_of_pattern();
    else if(g_row_data->command < SBM_MAX_TRANSPOSE) change_transpose(g_row_data->command);
    else g_psg_max_volume = g_row_data->command - SBM_MAX_TRANSPOSE;
  }
}

/*
 * Handle auto slides
 */
void do_auto_slides(void)
{
  for (uint8_t i = 0; i < SBM_NR_OF_SCC_CHANNELS; i++)
  {
    if(g_data_block.auto_volume_slide[i] == 0x10)
        g_data_block.volume_slide[i].active = false;
    else
    {
      g_data_block.volume_slide[i].active = true;

      uint8_t value = g_data_block.auto_volume_slide[i] & 0x1F;

      if(value <= 0x10)
      {
        g_data_block.volume_slide[i].direction = SBM_DIRECTION_DOWN;
        value = 0x10 - value;
      }
      else
        g_data_block.volume_slide[i].direction = SBM_DIRECTION_UP;

      value &= 0x0F;
      g_data_block.volume_slide[i].value = (value / (g_song_tempo + 1)) + 1;
      g_data_block.volume_slide[i].counter = value % (g_song_tempo + 1);
    }
  }
}

/*
 * Play a single row
 */
void play_row(void)
{
  /* Handle SCC */
  for(uint8_t i = 0; i < SBM_NR_OF_SCC_CHANNELS; i++)
  {
    uint8_t command = g_row_data->scc_data[i].command;
    uint8_t value   = g_row_data->scc_data[i].value;

    switch(command)
    {
      case SBM_COMMAND_CHANGE_VOLUME:
        change_volume(i, value);
        break;
      case SBM_COMMAND_NOTE_OFF:
        note_off(i);
        break;
      case SBM_COMMAND_CHANGE_INSTRUMENT:
        change_instrument(i, value);
        break;
      case SBM_COMMAND_PITCH_1_UP:
        pitch_1_up(i, value);
        break;
      case SBM_COMMAND_PITCH_1_DOWN:
        pitch_1_down(i, value);
        break;
      case SBM_COMMAND_PITCH_2_UP:
        pitch_2_up(i, value);
        break;
      case SBM_COMMAND_PITCH_2_DOWN:
        pitch_2_down(i, value);
        break;
      case SBM_COMMAND_MODULATE_UP:
        modulate_up(i, value);
        break;
      case SBM_COMMAND_MODULATE_DOWN:
        modulate_down(i, value);
        break;
      case SBM_COMMAND_DETUNE_UP:
        detune_up(i, value);
        break;
      case SBM_COMMAND_DETUNE_DOWN:
        detune_down(i, value);
        break;
      case SBM_COMMAND_VOLUME_SLIDE_UP:
        volume_slide_up(i, value);
        break;
      case SBM_COMMAND_VOLUME_SLIDE_DOWN:
        volume_slide_down(i, value);
        break;
      case SBM_COMMAND_AUTO_SLIDE_UP:
        auto_slide_up(i, value);
        break;
      case SBM_COMMAND_AUTO_SLIDE_DOWN:
        auto_slide_down(i, value);
        break;
      default:
        if(command < SBM_COMMAND_CHANGE_FREQUENCY)
          change_frequency(i, command, value);
        break;
    }
  }

  /* Handle PSG */
  if(g_row_data->psg_data)
  {
    g_psg_active = true;
    g_psg_instrument = g_row_data->psg_data - 1;
    g_psg_row = 0;

    g_psg_tempo = SBM_PSG_MAX_TEMPO;
    g_psg_tempo_count = 0;
    g_psg_wait = 0;

    g_psg_number_of_repeats = PSG_NO_REPEAT;        

    for(uint8_t i = 0; i < SBM_NR_OF_PSG_CHANNELS; i++) 
      g_psg_volume[i] = SBM_PSG_MAX_VOLUME;

    g_player_interface->write_psg_register(7, 0xBF);     
  }
}

/*
 * Handle volume slides
 */
void do_volume_slides(void)
{
  for(uint8_t i = 0; i < SBM_NR_OF_SCC_CHANNELS; i++)
  {
    if(g_data_block.volume_slide[i].active && (g_data_block.volume_slide[i].counter != 0))
    {
      g_data_block.volume_slide[i].counter--;
      if(g_data_block.volume_slide[i].direction == SBM_DIRECTION_UP)
      {
        if(g_song_volumes[i] + g_data_block.volume_slide[i].value <= SBM_MAX_VOLUME)
          g_song_volumes[i] += g_data_block.volume_slide[i].value; 
        else
          g_song_volumes[i] = SBM_MAX_VOLUME;
      }
      else
      {
        if(g_song_volumes[i] > g_data_block.volume_slide[i].value) 
          g_song_volumes[i] -= g_data_block.volume_slide[i].value;
        else
          g_song_volumes[i] = 0;
      }
    }
  }
}

/*
 * Handle pitch slides
 */
void do_pitch_slides(void)
{
  for(uint8_t i = 0; i < SBM_NR_OF_SCC_CHANNELS; i++)
  {
    if(g_data_block.pitch[i].active)
    {
      if(g_data_block.pitch[i].direction == SBM_DIRECTION_UP)
        g_song_frequencies[i] -= g_data_block.pitch[i].value;
      else
        g_song_frequencies[i] += g_data_block.pitch[i].value;
    }
  }
}

/*
 * Handle modulation
 */
void do_modulate(void)
{
  g_data_block.modulate_counter--;
  if(!g_data_block.modulate_counter)
  {
    g_data_block.modulate_counter = 3;

    for(uint8_t i = 0; i < SBM_NR_OF_SCC_CHANNELS; i++)
    {
      if(g_data_block.modulate[i].active)
      {
        if(g_data_block.modulate[i].direction == SBM_DIRECTION_UP)
        {
          g_data_block.modulate[i].direction = SBM_DIRECTION_DOWN;
          g_song_frequencies[i] -= g_data_block.modulate[i].value;
        }
        else
        {
          g_data_block.modulate[i].direction = SBM_DIRECTION_UP;
          g_song_frequencies[i] += g_data_block.modulate[i].value;
        }
      }
    }
  }
}

/*
 * Handle the PSG part
 */
void do_psg(void)
{
  bool end_of_pattern = false;

  if(!g_psg_active) return;

  if(g_psg_tempo_count)
  {
    g_psg_tempo_count--;
    return;
  }

  if(g_psg_wait)
  {
    g_psg_wait--;
    return;
  }

  if(g_psg_row == SBM_PSG_LAST_ROW)
  {
    g_psg_active = false;
    return;
  }

  g_psg_tempo_count = SBM_PSG_MAX_TEMPO - g_psg_tempo;

  g_player_interface->memory_activate_segment(g_instrument_segment);

  uint8_t command = g_psg_instruments[g_psg_instrument].data[g_psg_row].command;

  while(command)
  { 
    if(command < PSG_SET_REPEAT)
    {
      if(g_psg_number_of_repeats == PSG_NO_REPEAT)
      {
        g_psg_number_of_repeats = command;
        g_psg_repeat_row = g_psg_row;
      }
      break;
    }
    else if(command == PSG_DO_REPEAT)
    {
      if( g_psg_number_of_repeats != PSG_NO_REPEAT)
      {
        g_psg_number_of_repeats--;
        if(g_psg_number_of_repeats != PSG_NO_REPEAT)
        {
          g_psg_row = g_psg_repeat_row;
          command = g_psg_instruments[g_psg_instrument].data[g_psg_row].command;
        }
        else break;
      }
    }
    else if(command < PSG_WAIT)
    {
      g_psg_wait = command - PSG_DO_REPEAT;
      break;
    }
    else if(command == PSG_POINT)
    {
      g_psg_point = g_psg_row;
      break;
    }
    else if(command == PSG_GOTO_POINT)
    {
      g_psg_row = g_psg_point;
      command = g_psg_instruments[g_psg_instrument].data[g_psg_row].command;
    }
    else if(command == PSG_END_PATTERN)
    {
      end_of_pattern = true;
      break;
    }
    else if(command < PSG_NEW_TEMPO)
    {
      g_psg_tempo = command - 29;
      g_psg_tempo_count = SBM_PSG_MAX_TEMPO - g_psg_tempo;
      break;
    }
    else break;
  }

  for(uint8_t i = 0; i < SBM_NR_OF_PSG_CHANNELS; i++)
  {
    /* Frequency */
    uint16_t frequency = g_psg_instruments[g_psg_instrument].data[g_psg_row].frequency[i];

    if(frequency & PSG_FREQUENCY_DOWN)
    {
      uint16_t value = g_player_interface->read_psg_register(i * 2) + 256 * g_player_interface->read_psg_register((i * 2)+ 1);
      value = value - (frequency & 0xFF);
      g_player_interface->write_psg_register((i * 2), value & 0xFF);
      g_player_interface->write_psg_register((i * 2) + 1, value >> 8);
    }
    else if(frequency & PSG_FREQUENCY_UP)
    {
      uint16_t value = g_player_interface->read_psg_register(i * 2) + 256 * g_player_interface->read_psg_register((i * 2)+ 1);
      value = value + (frequency & 0xFF);
      g_player_interface->write_psg_register((i * 2), value & 0xFF);
      g_player_interface->write_psg_register((i * 2) + 1, value >> 8);
    }
    else
    {
      uint8_t value = g_player_interface->read_psg_register(7);

      if(frequency & PSG_FREQUENCY_OFF)
      {
        value = value | (0x01 << i);
      }
      else
      {
        value = value & ~(0x01 << i);
      }

      g_player_interface->write_psg_register((i * 2), frequency & 0xFF);
      g_player_interface->write_psg_register((i * 2) + 1, frequency >> 8);
      g_player_interface->write_psg_register(7, value);
    }
  }

  for(uint8_t i = 0; i < SBM_NR_OF_PSG_CHANNELS; i++)
  {
    uint8_t volume = g_psg_instruments[g_psg_instrument].data[g_psg_row].volume[i];
    if(volume & PSG_NOISE_CHANGE)
    {
      uint8_t value = g_player_interface->read_psg_register(7);
      value = value & ~(0x08 << i);
      g_player_interface->write_psg_register(7, value);
    }
    
    volume &= 0x3F;
    if(volume & PSG_VOLUME_DOWN)
    {
      volume &= 0x0F;
      if(g_psg_volume[i] > volume)
        g_psg_volume[i] -= volume;
      else
        g_psg_volume[i] = 0;
    }
    else if(volume & PSG_VOLUME_UP)
    {
      volume &= 0x0F;
      g_psg_volume[i] += volume;
      if(g_psg_volume[i] > SBM_PSG_MAX_VOLUME) g_psg_volume[i] = SBM_PSG_MAX_VOLUME;
    }
    else
    {
      if(volume) g_psg_volume[i] = volume;
    }

    if(g_psg_volume[i] > g_psg_max_volume) g_psg_volume[i] = g_psg_max_volume;
    g_player_interface->write_psg_register(8 + i, g_psg_volume[i]);
  }

  uint8_t noise_frequency = g_psg_instruments[g_psg_instrument].data[g_psg_row].noise_frequency;
  if(noise_frequency & PSG_NOISE_FREQUENCY_DOWN)
  {
    noise_frequency &= 0x01F;
    uint8_t value = g_player_interface->read_psg_register(6);
    value -= noise_frequency;
    g_player_interface->write_psg_register(6, value);
  } else if(noise_frequency & PSG_NOISE_FREQUENCY_UP)
  {
    noise_frequency &= 0x01F;
    uint8_t value = g_player_interface->read_psg_register(6);
    value += noise_frequency;
    g_player_interface->write_psg_register(6, value);
  }
  else
  {
    if(noise_frequency) g_player_interface->write_psg_register(6, noise_frequency);
  }

  g_player_interface->memory_activate_segment(g_song_data_segment);

  if(end_of_pattern)
    g_psg_row = SBM_PSG_LAST_ROW;
  else
    g_psg_row++;
}

/*
 * Change tempo
 */
void change_tempo(uint8_t tempo)
{
  g_song_tempo = SBM_MAX_TEMPO - tempo;
  g_tempo_counter =  g_song_tempo;
}

/*
 * Change transpose
 */
void change_transpose(uint8_t transpose)
{
  g_data_block.transpose = (int8_t)transpose - 33;
}

/*
 * Change volume for a channel
 */
void change_volume(uint8_t channel, uint8_t volume)
{
  volume = volume & 0x0F;
  if(volume) g_song_volumes[channel] = volume;
}

/*
 * Change frquency for a channel
 */
void change_frequency(uint8_t channel, uint8_t note, uint8_t volume)
{
  if(!(volume & 0xF0))
  {
    g_data_block.pitch[channel].active = false;
    g_data_block.modulate[channel].active = false;
  }

  uint8_t note_val = (uint8_t)(note + g_data_block.transpose);
  if(note_val >= 97) note_val = 96;
  note = note_val;

  uint16_t frequency = g_frequency_table[note - 1];

  frequency -= (g_detune[channel] - 128);

  g_song_frequencies[channel] = frequency;
  g_song_volumes[channel] = (volume & 0x0F);
}

/*
 * Set note off for a channel
 */
void note_off(uint8_t channel)
{
  g_song_frequencies[channel] = 0;
  g_data_block.pitch[channel].active = false;
  g_data_block.modulate[channel].active = false;
}

/*
 * Change the instrument for a channel
 */
void change_instrument(uint8_t channel, uint8_t instrument)
{
  if(channel == 4) return;
  if(g_data_block.last_instruments[channel] != instrument)
  {
    g_data_block.last_instruments[channel] = instrument;
        
    g_player_interface->memory_activate_segment(g_instrument_segment);
    g_player_interface->set_scc_waveform(channel, g_scc_instruments[instrument].data);
    g_player_interface->memory_activate_segment(g_song_data_segment);
  }
}

/*
 * Handle pitch 1 up
 */
void pitch_1_up(uint8_t channel, uint8_t value)
{
  g_data_block.modulate[channel].active = false;
  if(value)
  {
    g_data_block.pitch[channel].active = true;
    g_data_block.pitch[channel].type = 1;
    g_data_block.pitch[channel].direction = SBM_DIRECTION_UP;
    g_data_block.pitch[channel].value = value;
  }
  else
    g_data_block.pitch[channel].active = false;
}

/*
 * Handle pitch 1 down
 */
void pitch_1_down(uint8_t channel, uint8_t value)
{
  g_data_block.modulate[channel].active = false;
  if(value)
  {
    g_data_block.pitch[channel].active = true;
    g_data_block.pitch[channel].type = 1;
    g_data_block.pitch[channel].direction = SBM_DIRECTION_DOWN;
    g_data_block.pitch[channel].value = value;
  }
  else
    g_data_block.pitch[channel].active = false;
}

/*
 * Handle pitch 2 up
 */
void pitch_2_up(uint8_t channel, uint8_t value)
{
  g_data_block.modulate[channel].active = false;
  if(value)
  {
    g_data_block.pitch[channel].active = true;
    g_data_block.pitch[channel].type = 2;
    g_data_block.pitch[channel].direction = SBM_DIRECTION_UP;
    g_data_block.pitch[channel].value = value / (g_song_tempo + 1);
  }
  else
    g_data_block.pitch[channel].active = false;
}

/*
 * Handle pitch 2 down
 */
void pitch_2_down(uint8_t channel, uint8_t value)
{
  g_data_block.modulate[channel].active = false;
  if(value)
  {
    g_data_block.pitch[channel].active = true;
    g_data_block.pitch[channel].type = 2;
    g_data_block.pitch[channel].direction = SBM_DIRECTION_DOWN;
    g_data_block.pitch[channel].value = value / (g_song_tempo + 1);
  }
  else
    g_data_block.pitch[channel].active = false;
}

/*
 * Handle modulate up
 */
void modulate_up(uint8_t channel, uint8_t value)
{
  g_data_block.pitch[channel].active = false;
  g_data_block.modulate[channel].active = true;
  g_data_block.modulate[channel].direction = SBM_DIRECTION_UP;
  g_data_block.modulate[channel].value = value;
}

/*
 * Handle modulate down
 */
void modulate_down(uint8_t channel, uint8_t value)
{
  g_data_block.pitch[channel].active = false;
  g_data_block.modulate[channel].active = true;
  g_data_block.modulate[channel].direction = SBM_DIRECTION_DOWN;
  g_data_block.modulate[channel].value = value;
}

/*
 * Handle detune up
 */
void detune_up(uint8_t channel, uint8_t value)
{
  g_detune[channel] = value | 0x80;
}

/*
 * Handle detune down
 */
void detune_down(uint8_t channel, uint8_t value)
{
  g_detune[channel] = 0x80 - (value & 0x7F);
}

/*
 * Handle volume slide up
 */
void volume_slide_up(uint8_t channel, uint8_t value)
{
  g_data_block.volume_slide[channel].active = true;
  g_data_block.volume_slide[channel].direction = SBM_DIRECTION_UP;
  g_data_block.volume_slide[channel].value = (value / (g_song_tempo + 1)) + 1;
  g_data_block.volume_slide[channel].counter = value % (g_song_tempo + 1);
}

/*
 * Handle volume slide down
 */
void volume_slide_down(uint8_t channel, uint8_t value)
{
  g_data_block.volume_slide[channel].active = true;
  g_data_block.volume_slide[channel].direction = SBM_DIRECTION_DOWN;
  g_data_block.volume_slide[channel].value = (value / (g_song_tempo + 1)) + 1;
  g_data_block.volume_slide[channel].counter = value % (g_song_tempo + 1);
}

/*
 * Handle auto slide up
 */
void auto_slide_up(uint8_t channel, uint8_t value)
{
  g_data_block.auto_volume_slide[channel] = (value & 0x0F) | 0x10;
}

/*
 * Handle auto slide down
 */
void auto_slide_down(uint8_t channel, uint8_t value)
{
  g_data_block.auto_volume_slide[channel] = 0x10 - (value & 0x0F);
}
