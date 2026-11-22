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

  g_player_interface->file_read(&g_imf_data_size, sizeof(g_imf_data_size));
  g_imf_type = (g_imf_data_size == 0x0) ? IMF_TYPE_0 : IMF_TYPE_1;

  g_segment_index = 0;
  g_segment_list[g_segment_index] = g_player_interface->memory_get_initial_segment();

  uint16_t offset = 0;

  if(g_imf_type == IMF_TYPE_0)
  {
    /* Type 0 files have no length header, so the two bytes we already
       consumed as the length field are restored as zeros. */
    SONG_BASE[offset++] = 0;
    SONG_BASE[offset++] = 0;
  }

  for(;;)
  {
    const uint16_t request = SONG_DATA_SIZE - offset;

    uint16_t bytes_read = g_player_interface->file_read_to_segment(offset, request);

    if(g_imf_type == IMF_TYPE_0)
      g_imf_data_size += bytes_read;

    /* A short read means end of file, so loading is finished */
    if(bytes_read < request) break;

    g_segment_index++;
    g_segment_list[g_segment_index] = g_player_interface->memory_allocate_segment();
    g_player_interface->memory_activate_segment(g_segment_list[g_segment_index]);
    offset = 0;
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
  // No subsongs in this format
  subsong;

  g_segment_index = 0;
  g_player_interface->memory_activate_segment(g_segment_list[g_segment_index]);
  g_song_data = SONG_BASE;

  g_delay_counter = 0;
  g_index_pointer = 0;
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
    if(g_index_pointer > g_imf_data_size)
      return false;

    handle_imf_update();
  }

  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */

 /* ========================================================
 * get_next_data_byte
 *
 * Get next data byte from the IMF stream
 * ========================================================= */
uint8_t get_next_data_byte(void)
{
    uint8_t value = *g_song_data++;
    g_index_pointer++;

    if(g_song_data == (void*)(SONG_BASE_ADDRESS + SONG_DATA_SIZE))
    {
        g_song_data = SONG_BASE;
        g_player_interface->memory_activate_segment(g_segment_list[++g_segment_index]);
    }

    return value;
}

/* ========================================================
 * handle_imf_update
 *
 * Handles the update for the IMF format
 * ========================================================= */
void handle_imf_update(void)
{
    // Each event contains a register, value, and 16-bit delay
    uint8_t register_value = get_next_data_byte();
    uint8_t data_value = get_next_data_byte();

    g_delay_counter = get_next_data_byte();
    g_delay_counter += 256 * get_next_data_byte();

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

  OPL_1_WRITE(register_value, data_value);
}
