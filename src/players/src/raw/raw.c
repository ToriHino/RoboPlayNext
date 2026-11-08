/*
 * RoboPlay for MSX
 * Created by RoboSoft in 2026
 *
 * raw.c
 *
 * RAW: RAW OPL capture player
 */

#include <string.h>

#include "player_interface.h"
#include "raw.h"

#define READ_BUFFER       0xC000
#define READ_BUFFER_SIZE  0x1000

bool load(const char* file_name)
{
    /* Start with standard OPL2 mode */
    g_player_interface->use_audio_type(AUDIO_TYPE_OPL2_DUAL);

    g_player_interface->file_open(file_name);

    g_player_interface->file_read(&g_raw_header, sizeof(RAW_HEADER));
    if (strncmp(g_raw_header.signature, "RAWADATA", sizeof(g_raw_header.signature)))
    {
        g_player_interface->file_close();
        return false;
    }

    g_segment_index = 0;

    uint16_t bytes_read = 0;
    uint8_t* destination = SONG_BASE;
    do {
        destination = SONG_BASE;
        for(uint8_t i = 0; i < SONG_DATA_SIZE / READ_BUFFER_SIZE; i++)
        {
            /* It's not possible to read directly to non-primary mapper memory segments,
               so use a buffer inbetween. */
            bytes_read = g_player_interface->file_read((void*)READ_BUFFER, READ_BUFFER_SIZE);
            if(!bytes_read) break;

            memcpy(destination, (void*)READ_BUFFER, READ_BUFFER_SIZE);
            destination += READ_BUFFER_SIZE;
        }

        if(bytes_read)
        {
            g_segment_list[g_segment_index] = g_player_interface->memory_allocate_segment();
            g_player_interface->memory_activate_segment(g_segment_list[g_segment_index++]);
        }
    } while (bytes_read);

    for(uint8_t i = 0; i < 2; i++)
    {
        if(destination >= (uint8_t*)SONG_DATA_SIZE)
        {
            g_segment_list[g_segment_index] = g_player_interface->memory_allocate_segment();
            g_player_interface->memory_activate_segment(g_segment_list[g_segment_index++]);
            destination = SONG_BASE;
        }
        *destination++ = 0xff;
    }

    g_player_interface->file_close();

    return true;
}

bool update(void)
{
  uint8_t cmd, par;
  bool    set_speed;

  if(g_delay_counter)
  {
    g_delay_counter--;
    return true;
  }

  do
  {
    set_speed = false;
    cmd = g_song_data[g_position].command;
    par = g_song_data[g_position].parameter;

    switch(cmd)
    {
      case RAW_DELAY:
        g_delay_counter = par - 1;
        break;

      case RAW_CONTROL:
        if(par == RAW_CONTROL_TYPE_CLOCK)
        {
            set_speed = true;
            next_position();

            /* clock value is in the *next* entry */
            ((uint8_t *)&g_speed)[0] = g_song_data[g_position].parameter;
            ((uint8_t *)&g_speed)[1] = g_song_data[g_position].command;            
 
            g_player_interface->update_refresh_rate();
        }
        else
        {
            g_second_opl = (par == RAW_CONTROL_TYPE_SECOND_OPL);
        }
        break;

      case 0xff:
        if(par == 0xff) return false;
        break;

      default:
        if(g_second_opl)
        {
          if(cmd > 3)
            g_player_interface->write_opl_fm_register_1(cmd, par);
        }
        else
        {
          if(cmd > 4)
            g_player_interface->write_opl_fm_register(cmd, par);
        }
        break;
    }
    next_position();
  } while (set_speed || g_song_data[g_position].command);

  return true;
}

void rewind(int8_t subsong)
{
    /* No subsongs in this format */
    subsong;

    g_segment_index = 0;

    g_player_interface->memory_activate_segment(g_player_interface->memory_get_initial_segment());
    g_song_data = (RAW_DATA*)SONG_BASE_ADDRESS;

    g_position = 0;

    g_delay_counter = 0;
    g_speed = g_raw_header.clock;
    g_second_opl = false;
}

void command(const uint8_t id)
{
    /* No additional commmands supported */
    id;
}

float get_refresh_rate(void)
{ 
    return 1193180.0 / (float)(g_speed ? g_speed : 0xffff);
}

uint8_t get_subsongs(void)
{
    return 0;
}

const char* get_player_info(void)
{
    return "Raw AdLib Capture player V1.1 by RoboSoft.";
}

const char* get_song_title(void)
{
    return "-";
}

const char* get_song_author(void)
{
    return "-";
}

const char* get_song_description(void)
{
    return "-";
}

void next_position(void)
{
    g_position++;
    if(g_position >= SONG_DATA_SIZE/2)
    {
        g_position = 0;
        g_player_interface->memory_activate_segment(++g_segment_index);
    }
}