/*
 * DRO: DOSBox Raw OPL player implementation for RoboPlay
 */

#include <string.h>

#include "player_interface.h"
#include "dro.h"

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

  // Read the common .dro header to check this is a valid .dro file
  g_player_interface->file_read(&g_dro_header, sizeof(DRO_HEADER));
  if(strncmp(g_dro_header.signature, "DBRAWOPL", 8))
  {
    g_player_interface->file_close();
    return false; /* Invalid file signature */
  }

  uint32_t data_size;

  // Determine the .dro version and read the appropriate header structure
  if(g_dro_header.version_major == 0 && g_dro_header.version_minor == 1)
  {
    g_dro_type = DRO_TYPE_0_1;
    g_player_interface->file_read(&g_dro1_header, sizeof(DRO1_HEADER));

    data_size = g_dro1_header.length_bytes;
    if(g_dro1_header.hardware_extra[0] != 0x00 || g_dro1_header.hardware_extra[1] != 0x00 || g_dro1_header.hardware_extra[2] != 0x00)
    {
      // Early version of DRO 0.1 only used a single byte for hardware information, so rewind to read the hardware 
      // type bytes again as part of the register data. */   
      g_player_interface->file_seek(-3, FILE_SEEK_CURRENT);
      data_size -= 3;
    }

    // Indicate which audio types are used
    switch(g_dro1_header.hardware_type)
    {
      case CHIP_TYPE_OPL2: g_player_interface->use_audio_type(AUDIO_TYPE_OPL2); break;
      case CHIP_TYPE_OPL3: g_player_interface->use_audio_type(AUDIO_TYPE_OPL3); break;
      case CHIP_TYPE_DUAL_OPL2: g_player_interface->use_audio_type(AUDIO_TYPE_OPL2_DUAL); break;
    }
  }
  else if(g_dro_header.version_major == 2)
  {
    g_dro_type = DRO_TYPE_2_0;
    g_player_interface->file_read(&g_dro2_header, sizeof(DRO2_HEADER));
    g_player_interface->file_read(g_code_map, g_dro2_header.code_map_length);

    // Each pair consists of two bytes
    data_size = g_dro2_header.length_pairs * 2;

    // Indicate which audio types are used
    switch(g_dro2_header.hardware_type)
    {
      case CHIP_TYPE_OPL2: g_player_interface->use_audio_type(AUDIO_TYPE_OPL2); break;
      case CHIP_TYPE_OPL3: g_player_interface->use_audio_type(AUDIO_TYPE_OPL3); break;
      case CHIP_TYPE_DUAL_OPL2: g_player_interface->use_audio_type(AUDIO_TYPE_OPL2_DUAL); break;
    }
  }
  else
  {
    g_player_interface->file_close();
    return false; /* Unsupported version */
  }

  // Load the entire register dump into memory. 
  bool result = g_player_interface->stream_read_from_file(data_size);

  // And finally close the file
  g_player_interface->file_close();

  return result;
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

  g_player_interface->stream_seek(0);
  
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
 * DRO1 update handler
 *
 * Handles the update for the DRO1 format
 * ========================================================= */
void handle_dro_1_update(void)
{
  uint8_t data_value;
  
  uint8_t register_value = g_player_interface->stream_read_u8();
  g_index_pointer++;

  switch(register_value)
  {
    case 0x00:
      g_delay_counter = g_player_interface->stream_read_u8();
      g_index_pointer++;
      break;
    case 0x01:
      g_delay_counter = g_player_interface->stream_read_u8();
      g_index_pointer++;
      g_delay_counter += (256 * g_player_interface->stream_read_u8());
      g_index_pointer++;
      break;
    case 0x02:
      g_high_opl_chip = false;
      break;
    case 0x03:
      g_high_opl_chip = true;
      break;
    case 0x04:
      register_value = g_player_interface->stream_read_u8();
      g_index_pointer++;
    default:
      data_value = g_player_interface->stream_read_u8();
      g_index_pointer++;

    // Send update to OPL
    if(g_high_opl_chip)
        g_player_interface->write_opl_fm_register_1(register_value, data_value);
    else
        g_player_interface->write_opl_fm_register(register_value, data_value);
  }
}

/* ========================================================
 * DRO2 update handler
 *
 * Handles the update for the DRO2 format
 * ========================================================= */
void handle_dro_2_update(void)
{
  uint8_t register_index = g_player_interface->stream_read_u8();
  uint8_t value = g_player_interface->stream_read_u8();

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
      g_player_interface->write_opl_fm_register_1(actual_register, value);
    }
    else
    {
      actual_register = g_code_map[register_index];
      g_player_interface->write_opl_fm_register(actual_register, value);
    }
  }
}