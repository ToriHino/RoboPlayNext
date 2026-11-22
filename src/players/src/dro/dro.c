/*
 * DRO: DOSBox Raw OPL player implementation for RoboPlay
 */

#include <string.h>

#include "player_interface.h"
#include "dro.h"

#define READ_BUFFER       0xC000
#define READ_BUFFER_SIZE  0x1000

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
  return "DOSBox Raw OPL Player v1.0 by RoboSoft";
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
 * Returns the description of the currently loaded song.
 * ========================================================= */
const char* get_song_description(void)
{
  if(g_dro_type == DRO_TYPE_0_1)
  {
    switch(g_dro1_header.hardware_type)
    {
      case CHIP_TYPE_OPL2: return "DRO 0.1 format (OPL2 register dumps)"; break;
      case CHIP_TYPE_OPL3: return "DRO 0.1 format (OPL3 register dumps)"; break;
      case CHIP_TYPE_DUAL_OPL2: return "DRO 0.1 format (dual OPL2 register dumps)"; break;
      default: return "DRO 0.1 format (OPL register dumps of unknown type)";
    }
  }
  else if(g_dro_type == DRO_TYPE_2_0)
  {
    switch(g_dro2_header.hardware_type)
    {
      case CHIP_TYPE_OPL2: return "DRO 2.0 format (OPL2 register dumps)"; break;
      case CHIP_TYPE_OPL3: return "DRO 2.0 format (OPL3 register dumps)"; break;
      case CHIP_TYPE_DUAL_OPL2: return "DRO 2.0 format (dual OPL2 register dumps)"; break;
      default: return "DRO 2.0 format (OPL register dumps of unknown type)";
    }
  }
  else
  {
    return "Unknown DRO format";
  }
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
  // Set to a fixed refresh rate of 1000 Hz
  return 1000.0f;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified DRO file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char* const file_name)
{
  g_player_interface->file_open(file_name);

  g_player_interface->file_read(&g_dro_header, sizeof(DRO_HEADER));
  if(strncmp(g_dro_header.signature, "DBRAWOPL", sizeof(g_dro_header.signature)))
  {
      g_player_interface->file_close();
      return false;
  }

  if(g_dro_header.version_major == 0 && g_dro_header.version_minor == 1)
  {
      g_dro_type = DRO_TYPE_0_1;
  }
  else if(g_dro_header.version_major == 2 && g_dro_header.version_minor == 0)
  {
      g_dro_type = DRO_TYPE_2_0;
  }
  else
  {
      g_player_interface->file_close();
      return false;
  }

  g_segment_index = 0;
  g_segment_list[g_segment_index++] = g_player_interface->memory_get_initial_segment();

  uint32_t data_size = 0;
  uint16_t page_left = SONG_DATA_SIZE;
  uint8_t* destination = SONG_BASE;

  if(g_dro_type == DRO_TYPE_0_1)
  {
      g_player_interface->file_read(&g_dro1_header, sizeof(DRO1_HEADER));

      data_size = g_dro1_header.length_bytes;
      if(g_dro1_header.hardware_extra[0] != 0x00 || g_dro1_header.hardware_extra[1] != 0x00 || g_dro1_header.hardware_extra[2] != 0x00)
      {
          // Early version of DRO 0.1 only used single uint8_t for hardware_type
          *destination++ = g_dro1_header.hardware_extra[0];
          *destination++ = g_dro1_header.hardware_extra[1];
          *destination++ = g_dro1_header.hardware_extra[2];

          data_size -= 3;
          page_left -= 3;
      }

      // Indicate which audio types are used
      switch(g_dro1_header.hardware_type)
      {
        case CHIP_TYPE_OPL2: g_player_interface->use_audio_type(AUDIO_TYPE_OPL2); break;
        case CHIP_TYPE_OPL3: g_player_interface->use_audio_type(AUDIO_TYPE_OPL3); break;
        case CHIP_TYPE_DUAL_OPL2: g_player_interface->use_audio_type(AUDIO_TYPE_OPL2_DUAL); break;
      }      
  }
  else
  {
      g_player_interface->file_read(&g_dro2_header, sizeof(DRO2_HEADER));
      g_player_interface->file_read(g_code_map, g_dro2_header.code_map_length);

      data_size = g_dro2_header.length_pairs * 2;

      // Indicate which audio types are used
      switch(g_dro2_header.hardware_type)
      {
        case CHIP_TYPE_OPL2: g_player_interface->use_audio_type(AUDIO_TYPE_OPL2); break;
        case CHIP_TYPE_OPL3: g_player_interface->use_audio_type(AUDIO_TYPE_OPL3); break;
        case CHIP_TYPE_DUAL_OPL2: g_player_interface->use_audio_type(AUDIO_TYPE_OPL2_DUAL); break;
      }
  }

  uint16_t read_size = 0;
  uint16_t bytes_read = 0;
  while(data_size > 0)
  {
      read_size = (data_size < READ_BUFFER_SIZE) ? data_size : READ_BUFFER_SIZE;
      read_size = (read_size < page_left) ? read_size : page_left;

      /* It's not possible to read directly to non-primary mapper memory segments,
          so use a buffer inbetween. */
      bytes_read = g_player_interface->file_read((void*)READ_BUFFER, read_size);
      memcpy(destination, (void*)READ_BUFFER, bytes_read);

      data_size -= bytes_read;
      destination += bytes_read;
      page_left -= bytes_read;
      if(page_left == 0)
      {
          g_segment_list[g_segment_index] = g_player_interface->memory_allocate_segment();
          g_player_interface->memory_activate_segment(g_segment_list[g_segment_index++]);

          page_left = SONG_DATA_SIZE;
          destination = SONG_BASE;
      }
  }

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
  // No subsongs supported for this format
  subsong;

  g_segment_index = 0;
  g_player_interface->memory_activate_segment(g_segment_list[g_segment_index]);
  g_song_data = SONG_BASE;
 
  g_delay_counter = 0;
  g_index_pointer = 0;

  g_high_opl_chip = false;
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
  if(g_delay_counter) g_delay_counter--;

  while(!g_delay_counter)
  {
    if(g_dro_type == DRO_TYPE_0_1)
    {
      if(g_index_pointer > g_dro1_header.length_bytes) return false;

      handle_dro_1_update();
    }
    else
    {
      if(++g_index_pointer > g_dro2_header.length_pairs) return false;

      handle_dro_2_update();
    }
  }

  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */

/* ========================================================
 * get_next_data_byte
 *
 * Get next data byte from the DRO stream
 * ========================================================= */
uint8_t get_next_data_byte(void)
{
    uint8_t value = *g_song_data++;

    if(g_song_data == (void*)(SONG_BASE_ADDRESS + SONG_DATA_SIZE))
    {
        g_song_data = SONG_BASE;
        g_player_interface->memory_activate_segment(g_segment_list[++g_segment_index]);
    }

    return value;
}

/* ========================================================
 * handle_dro_1_update
 *
 * Handles the update for the DRO1 format
 * ========================================================= */
void handle_dro_1_update(void)
{
  uint8_t data_value;
  
  uint8_t register_value = get_next_data_byte();
  g_index_pointer++;

  switch(register_value)
  {
    case 0x00:
      g_delay_counter = get_next_data_byte();
      g_index_pointer++;
      break;
    case 0x01:
      g_delay_counter = get_next_data_byte();
      g_index_pointer++;
      g_delay_counter += (256 * get_next_data_byte());
      g_index_pointer++;
      break;
    case 0x02:
      g_high_opl_chip = false;
      break;
    case 0x03:
      g_high_opl_chip = true;
      break;
    case 0x04:
      register_value = get_next_data_byte();
      g_index_pointer++;
    default:
      data_value = get_next_data_byte();
      g_index_pointer++;

    // Send update to OPL
    if(g_high_opl_chip)
        OPL_2_WRITE(register_value, data_value);
    else
        OPL_1_WRITE(register_value, data_value);
  }
}

/* ========================================================
 * handle_dro_2_update
 *
 * Handles the update for the DRO2 format
 * ========================================================= */
void handle_dro_2_update(void)
{
  uint8_t register_index = get_next_data_byte();
  uint8_t value = get_next_data_byte();

  if(register_index == g_dro2_header.short_delay_code)
  {
    g_delay_counter = value + 1;
  }
  else if(register_index == g_dro2_header.long_delay_code)
  {
    g_delay_counter = (value + 1) << 8;
  }
  else
  {
    uint8_t actual_register;

    if(register_index & 0x80)
    {
      register_index &= 0x7f;
      actual_register = g_code_map[register_index];
      OPL_2_WRITE(actual_register, value);
    }
    else
    {
      actual_register = g_code_map[register_index];
      OPL_1_WRITE(actual_register, value);
    }
  }
}