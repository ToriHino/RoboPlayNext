/*
 * RAW: RAW OPL capture player implementation for RoboPlay
 */

#include <string.h>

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
    return false; /* Invalid file signature */
  }

  /* Load the remainder of the file into the stream (length 0 = until EOF) */
  bool result = g_player_interface->stream_read_from_file(0);

  g_player_interface->file_close();

  if(!result) return false;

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

  g_player_interface->stream_seek(0);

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
  if(g_delay_counter) g_delay_counter--;

  while(!g_delay_counter)
  {
    /* A record is 2 bytes: parameter (low byte), command (high byte) */
    uint16_t record = g_player_interface->stream_read_u16();

    /* stream_at_end() is true once we've read past the real data */
    if(g_player_interface->stream_at_end()) return false;

    uint8_t parameter = (uint8_t)record;
    uint8_t command   = (uint8_t)(record >> 8);

    switch(command)
    {
      case RAW_DELAY:
        g_delay_counter = parameter;
        break;

      case RAW_CONTROL:
        if(parameter == RAW_CONTROL_TYPE_CLOCK)
        {
          /* The next record holds the new clock value */
          g_speed = g_player_interface->stream_read_u16();
          if(g_player_interface->stream_at_end()) return false;

          g_player_interface->update_refresh_rate();
        }
        else
        {
          g_second_opl_selected = (parameter == RAW_CONTROL_TYPE_SECOND_OPL);
        }
        break;

      case RAW_END:
        if(parameter == 0xff) return false;
        break;

      default:
        if(g_second_opl_selected)
        {
          if(command > 3) g_player_interface->write_opl_fm_register_1(command, parameter);
        }
        else
        {
          if(command > 4) g_player_interface->write_opl_fm_register(command, parameter);
        }
        break;
    }
  }

  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */

/* ========================================================
 * raw_detect_opl_type
 *
 * Scan the start of the stream and return the most likely
 * hardware type. Leaves the stream rewound to the start.
 * ======================================================== */
static RAW_OPL_TYPE raw_detect_opl_type(void)
{
  uint16_t examined = 0;
  bool second_selected = false;
  bool second_seen = false;
  bool opl3_hint = false;

  g_player_interface->stream_seek(0);

  while(examined++ < RAW_DETECT_MAX_RECORDS)
  {
    uint16_t record = g_player_interface->stream_read_u16();
    if(g_player_interface->stream_at_end()) break;

    uint8_t parameter = (uint8_t)record;
    uint8_t command   = (uint8_t)(record >> 8);

    if(command == RAW_END && parameter == 0xff) break;

    if(command == RAW_CONTROL)
    {
      if(parameter == RAW_CONTROL_TYPE_CLOCK)
      {
        /* Skip the clock value record, it isn't a command */
        g_player_interface->stream_read_u16();
        if(g_player_interface->stream_at_end()) break;
      }
      else
      {
        second_selected = (parameter == RAW_CONTROL_TYPE_SECOND_OPL);
        if(second_selected) second_seen = true;
      }
    }
    else if(command != RAW_DELAY)
    {
      /* OPL3 enable: bit 0 of register 0x05 in the second register bank (0x105) */
      if(second_selected && command == 0x05 && (parameter & 0x01)) opl3_hint = true;
    }
  }

  g_player_interface->stream_seek(0);

  if(opl3_hint)    return RAW_OPL_TYPE_OPL3;
  if(second_seen)  return RAW_OPL_TYPE_DUAL_OPL2;
  return RAW_OPL_TYPE_OPL2;
}