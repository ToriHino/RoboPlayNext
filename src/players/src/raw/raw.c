/*
 * RAW: RAW OPL capture player implementation for RoboPlay
 */

#include <string.h>

#define READ_BUFFER       0xC000
#define READ_BUFFER_SIZE  0x1000

#include "player_interface.h"
#include "raw.h"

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
  return "Raw AdLib Capture player V1.1 by RoboSoft";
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
  switch(g_opl_type)
  {
    case RAW_OPL_TYPE_OPL2:      return "OPL2 Capture";
    case RAW_OPL_TYPE_DUAL_OPL2: return "Dual OPL2 capture";
    case RAW_OPL_TYPE_OPL3:      return "OPL3 Capture";
  }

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
  return 1193180.0f / (float)(g_speed ? g_speed : 0xffff);
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified RAW file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char* const file_name)
{
  g_player_interface->file_open(file_name);

  g_player_interface->file_read(&g_raw_header, sizeof(RAW_HEADER));
  if(strncmp(g_raw_header.signature, "RAWADATA", sizeof(g_raw_header.signature)))
  {
    g_player_interface->file_close();
    return false; // Invalid file signature
  }

  // The first segment is the one the host already activated for us
  g_segment_index = 0;
  g_segment_list[g_segment_index++] = g_player_interface->memory_get_initial_segment();

  // Page the song data into mapper segments. Reading directly into a
  // non-primary segment isn't possible, so go through a buffer.
  uint8_t* destination = SONG_BASE;
  uint16_t bytes_read;
  do
  {
    bytes_read = g_player_interface->file_read((void*)READ_BUFFER, READ_BUFFER_SIZE);
    if(!bytes_read) break;

    // Start a new segment when this chunk would not fit
    if(destination + bytes_read > SONG_BASE + SONG_DATA_SIZE)
    {
      g_segment_list[g_segment_index] = g_player_interface->memory_allocate_segment();
      g_player_interface->memory_activate_segment(g_segment_list[g_segment_index++]);
      destination = SONG_BASE;
    }

    memcpy(destination, (void*)READ_BUFFER, bytes_read);
    destination += bytes_read;
  } while(true);

  // Terminate the stream with an end record (0xff 0xff)
  if(destination + sizeof(RAW_DATA) > SONG_BASE + SONG_DATA_SIZE)
  {
    g_segment_list[g_segment_index] = g_player_interface->memory_allocate_segment();
    g_player_interface->memory_activate_segment(g_segment_list[g_segment_index++]);
    destination = SONG_BASE;
  }
  *destination++ = 0xff;
  *destination   = 0xff;

  g_player_interface->file_close();

  g_speed = g_raw_header.clock;
  g_opl_type = raw_detect_opl_type();

  switch(g_opl_type)
  {
    case RAW_OPL_TYPE_OPL2:      g_player_interface->use_audio_type(AUDIO_TYPE_OPL2); break;
    case RAW_OPL_TYPE_DUAL_OPL2: g_player_interface->use_audio_type(AUDIO_TYPE_OPL2_DUAL); break;
    case RAW_OPL_TYPE_OPL3:      g_player_interface->use_audio_type(AUDIO_TYPE_OPL3); break;
  }

  return true;
}

/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(const uint8_t subsong)
{
  /* No subsongs supported for this format */
  subsong;

  g_segment_index = 0;
  g_player_interface->memory_activate_segment(g_segment_list[g_segment_index]);
  g_song_data = SONG_BASE;

  g_position = 0;

  g_delay_counter = 0;
  g_speed = g_raw_header.clock;
  g_second_opl_selected = false;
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
  bool set_speed = false;

  if(g_delay_counter)
  {
      g_delay_counter--;
      return true;
  }

  do
  {
    set_speed = false;
    switch(g_song_data[g_position].command)
    {
      case RAW_DELAY:
        g_delay_counter = g_song_data[g_position].parameter - 1;
        break;

      case RAW_CONTROL:
        if(g_song_data[g_position].parameter == RAW_CONTROL_TYPE_CLOCK)
        {
          set_speed = true;
          next_position();

          g_speed = g_song_data[g_position].parameter + ((uint16_t)g_song_data[g_position].command << 8);
          g_player_interface->update_refresh_rate();
        }
        else
        {
          g_second_opl_selected = (g_song_data[g_position].parameter == RAW_CONTROL_TYPE_SECOND_OPL);
        }
        break;

      case RAW_END:
        if(g_song_data[g_position].parameter == 0xff) return false;
        break;

      default:
        if(g_second_opl_selected)
        {
          if(g_song_data[g_position].command > 3)
            OPL_2_WRITE(g_song_data[g_position].command, g_song_data[g_position].parameter);
        }
        else
        {
          if(g_song_data[g_position].command > 4)
            OPL_1_WRITE(g_song_data[g_position].command, g_song_data[g_position].parameter);
        }
    }
    next_position();
  } while (g_song_data[g_position].command || set_speed);

  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */

/* ========================================================
 * next_position
 *
 * Go to next position within the RAW stream
 * ======================================================== */
void next_position(void)
{
  g_position++;
  if(g_position >= SONG_DATA_SIZE/2)
  {
    g_position = 0;
    g_player_interface->memory_activate_segment(g_segment_list[++g_segment_index]);
  }
}

/* ========================================================
 * raw_detect_opl_type
 *
 * Scan the start of the song data and return the most likely
 * hardware type. Leaves the player rewound to the start.
 * ======================================================== */
static RAW_OPL_TYPE raw_detect_opl_type(void)
{
  uint16_t examined = 0;
  bool second_selected = false;
  bool second_seen = false;
  bool opl3_hint = false;

  // Start at the first record of the first segment
  g_segment_index = 0;
  g_player_interface->memory_activate_segment(g_segment_list[g_segment_index]);
  g_song_data = SONG_BASE;
  g_position = 0;

  while(examined++ < RAW_DETECT_MAX_RECORDS)
  {
    uint8_t parameter = g_song_data[g_position].parameter;
    uint8_t command   = g_song_data[g_position].command;

    if(command == RAW_END && parameter == 0xff) break;

    if(command == RAW_CONTROL)
    {
      if(parameter == RAW_CONTROL_TYPE_CLOCK)
      {
        // Skip the clock value record, it isn't a command
        next_position();
      }
      else
      {
        second_selected = (parameter == RAW_CONTROL_TYPE_SECOND_OPL);
        if(second_selected) second_seen = true;
      }
    }
    else if(command != RAW_DELAY)
    {
      // OPL3 enable: bit 0 of register 0x05 in the second register bank (0x105)
      if(second_selected && command == 0x05 && (parameter & 0x01)) opl3_hint = true;
    }

    next_position();
  }

  // Leave the player in its rewound state
  g_segment_index = 0;
  g_player_interface->memory_activate_segment(g_segment_list[g_segment_index]);
  g_song_data = SONG_BASE;
  g_position = 0;

  if(opl3_hint)   return RAW_OPL_TYPE_OPL3;
  if(second_seen) return RAW_OPL_TYPE_DUAL_OPL2;
  return RAW_OPL_TYPE_OPL2;
}