/*
 * IMF: id Software Music Format playerimplementation for RoboPlay
 */

#include <string.h>

#include "player_interface.h"
#include "imf.h"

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
  return "id Software Music Format player V1.0 by RoboSoft";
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
 * Get additional description of currently loaded song
 * ========================================================= */
const char* get_song_description(void)
{
  if(g_imf_type == IMF_TYPE_0)
    return "IMF type 0 file";
  else
    return "IMF type 1 file";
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
 * Loads the specified IMF or WLF file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char *file_name)
{  
  // IMF playback uses OPL2
  g_player_interface->use_audio_type(AUDIO_TYPE_OPL2);

  const char* extension = &file_name[strlen(file_name)-3];
  
  if(!strcmp(extension, "WLF"))
  {
    // WLF files use a refresh rate of 700 Hz
    g_refresh = 700.0;
  }
  else
  {
    // IMF files use a refresh rate of 560 Hz
    g_refresh = 560.0;
  }

  g_player_interface->file_open(file_name);

  // A zero length marks a type 0 file; other files store their data length here
  static uint16_t g_imf_data_size;
  g_player_interface->file_read(&g_imf_data_size, sizeof(g_imf_data_size));
  g_imf_type = (g_imf_data_size == 0x0) ? IMF_TYPE_0 : IMF_TYPE_1;

  uint32_t stream_length = g_imf_data_size;
  if(g_imf_type == IMF_TYPE_0)
  {
    // Type 0 files have no length header, so include the first two bytes
    g_player_interface->file_seek(0, FILE_SEEK_START);
    stream_length = 0;
  }

  // Let the player host page the song data into the stream
  bool result = g_player_interface->stream_read_from_file(stream_length);

  g_player_interface->file_close();

  return result;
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

  // Restart the stream and clear the event delay
  g_player_interface->stream_seek(0);

  g_delay_counter = 0;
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
  if(g_delay_counter)
  {
    g_delay_counter--;
  }

  while(!g_delay_counter)
  {
    // No complete event remains once the stream is exhausted
    if(g_player_interface->stream_at_end())
      return false;

    handle_imf_update();
  }

  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */

/*
 * Reads and applies one IMF event from the playback stream.
 */
void handle_imf_update(void)
{
    // Each event contains a register, value, and 16-bit delay
    uint8_t register_value = g_player_interface->stream_read_u8();
    uint8_t data_value = g_player_interface->stream_read_u8();

    g_delay_counter = g_player_interface->stream_read_u16();

    // Scale operator volume values for the OPL playback level
    switch(register_value)
    {
      case 0x43:
      case 0x44:
      case 0x45:
      case 0x4B:
      case 0x4C:
      case 0x4D:
      case 0x53:
      case 0x54:
      case 0x55:
          data_value = (data_value & 0xC0) + ((data_value & 0x3F) >> 1);
  }

  g_player_interface->write_opl_fm_register(register_value, data_value);
}
