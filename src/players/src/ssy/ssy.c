/*
 * SSY: PETSCII Robots Adlib player player implementation for RoboPlay
 */

#include <string.h>

#include "player_interface.h"
#include "ssy.h"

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
  return "PETSCII Robots Adlib player V1.0 by RoboSoft";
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
  /* Fixed replay rate of 72.8Hz */
  return 72.8;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified SA2 file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(char *const file_name)
{  
  g_player_interface->use_audio_type(AUDIO_TYPE_OPL2_DUAL);

  g_player_interface->file_open(file_name);

  uint8_t segment_index = 0;
  g_segment_list[segment_index] = g_player_interface->memory_get_initial_segment();

  uint16_t page_left = SONG_DATA_SIZE;
  uint8_t* destination = SONG_BASE;

  uint16_t bytes_read = 0;
  do
  {
    /* It's not possible to read directly to non-primary mapper memory segments,
        so use a buffer inbetween. */
    bytes_read = g_player_interface->file_read((void*)READ_BUFFER, READ_BUFFER_SIZE);
    memcpy(destination, (void*)READ_BUFFER, bytes_read);

    destination += bytes_read;
    page_left -= bytes_read;
    if(page_left == 0)
    {
      segment_index++;
      g_segment_list[segment_index] = g_player_interface->memory_allocate_segment();
      g_player_interface->memory_activate_segment(g_segment_list[segment_index]);

      page_left = SONG_DATA_SIZE;
      destination = SONG_BASE;
    }
  } while(bytes_read > 0);

  g_player_interface->file_close();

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

    for(uint8_t channel = 0; channel < MAX_NR_OF_CHANNELS; channel++)
    {
      g_wait[channel] = 0;
      g_ret[channel].ptr = 0;
      g_ptr[channel].ptr = 0;
      g_loop[channel].ptr = 0;
      g_pitch_1[channel] = 0;
      g_pitch_2[channel] = 0;
      g_volprev[channel] = 0;
      g_refprev[channel].ptr = 0;
      g_keyoff[channel] = 0;
      g_volopl[channel] = 0;
      for(uint8_t i = 0; i < NR_OF_REGS; i++)
      {
        g_opl_regs[channel][i] = 0;
        g_opl_prev[channel][i] = 255;
      }
    }

    g_player_interface->memory_activate_segment(g_segment_list[0]);
    uint8_t* song_data = SONG_BASE;
    g_nr_of_channels = *(song_data + 1) + 1;

    for(uint8_t channel = 1; channel < MAX_NR_OF_CHANNELS; channel++)
    {
      if(channel < g_nr_of_channels)
      {
        uint16_t ptr = (( *(song_data + (channel << 1) + 1) << 8 ) + *(song_data + (channel << 1)) );

        g_ptr[channel].ptr     = song_data + (ptr % SONG_DATA_SIZE);       
        g_ptr[channel].segment = (ptr / SONG_DATA_SIZE);

        g_loop[channel] = g_ptr[channel];
        g_volprev[channel] = 0xff;
      }
      else g_ptr[channel].ptr = NULL;
    }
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
  for(uint8_t channel = 1; channel < g_nr_of_channels; channel++)
  {
    if(g_wait[channel] != 0)
    {
      g_wait[channel]--;
      if(g_wait[channel] != 0) continue;
    }

    if(g_ptr[channel].ptr != 0)
    {
       g_player_interface->memory_activate_segment(g_segment_list[g_ptr[channel].segment]);

       while(true)
       {
         uint8_t data = *(g_ptr[channel].ptr);
        increment_ptr(channel);

        if(data < 0xC0)
        {
          g_wait[channel] = data;
          break;
        }
        else if(data < 0xD0)
        {
          /* SPKR volume */
        }
        else if(data == 0xD0)
        {
          g_pitch_1[channel] &= 0xFF00;
          g_pitch_1[channel] |= *(g_ptr[channel].ptr);
          increment_ptr(channel);
          break;
        }
        else if(data == 0xD1)
        {
          g_pitch_1[channel] &= 0x00FF;
          g_temp = *(g_ptr[channel].ptr);
          g_temp <<= 8;
          g_pitch_1[channel] |= g_temp;
          increment_ptr(channel);
          break;
        }
        else if(data == 0xD2)
        {
          g_pitch_1[channel] = *(g_ptr[channel].ptr);
          increment_ptr(channel);
          g_temp = *(g_ptr[channel].ptr);
          g_temp <<= 8;
          g_pitch_1[channel] += g_temp;
          increment_ptr(channel);
          break;
        }
        else if(data == 0xD3)
        {
          data = *(g_ptr[channel].ptr);
          increment_ptr(channel);
          g_ret[channel] = g_ptr[channel];
          g_ptr[channel].ptr -= (2 + data);
          if(g_ptr[channel].ptr < SONG_BASE)
          {
            g_ptr[channel].ptr += SONG_DATA_SIZE;
            g_ptr[channel].segment--;
            g_player_interface->memory_activate_segment(g_segment_list[g_ptr[channel].segment]); 
          }
          g_refprev[channel] = g_ptr[channel];
        }
        else if(data == 0xD4)
        {
          g_pitch_2[channel] &= 0xFF00;
          g_pitch_2[channel] |= *(g_ptr[channel].ptr);
          g_pitch_1[channel] = ~g_pitch_2[channel];
          increment_ptr(channel);
          break;
        }
        else if(data == 0xD5)
        {
          g_pitch_2[channel] &= 0x00FF;
          g_temp = *(g_ptr[channel].ptr);
          g_temp <<= 8;
          g_pitch_2[channel] |= g_temp;
          g_pitch_1[channel] = ~g_pitch_2[channel];
          increment_ptr(channel);
          break;
        }
        else if(data == 0xD6)
        {
          g_pitch_2[channel] = *(g_ptr[channel].ptr);
          increment_ptr(channel);
          g_temp = *(g_ptr[channel].ptr);
          g_temp <<= 8;
          g_pitch_2[channel] += g_temp;
          g_pitch_1[channel] = ~g_pitch_2[channel];
          increment_ptr(channel);
          break;
        }
        else if(data == 0xD7)
        {
          g_ret[channel] = g_ptr[channel];
          g_ptr[channel] = g_refprev[channel];
          g_player_interface->memory_activate_segment(g_segment_list[g_ptr[channel].segment]);
        }
        else if(data == 0xD8)
        {
          /* SSY_TANDY_MODE */
          increment_ptr(channel);
        }
        else if(data < 0xE3)
        {
          g_opl_regs[channel][data - 0xD9] = *(g_ptr[channel].ptr);
          increment_ptr(channel);
        }
        else if(data == 0xE3)
        {
          g_volopl[channel] = *(g_ptr[channel].ptr);
          increment_ptr(channel);
        }
        else if(data == 0xE4)
        {
          g_keyoff[channel] = data;
        }
        else if(data == 0xFC)
        {
          if(g_ret[channel].ptr != 0)
          {
          g_ptr[channel] = g_ret[channel];
          g_player_interface->memory_activate_segment(g_segment_list[g_ptr[channel].segment]);
          g_ret[channel].ptr = 0;
          }
        }
        else if(data == 0xFD)
        {
          uint8_t temp = *(g_ptr[channel].ptr);
          increment_ptr(channel);
          g_temp = *(g_ptr[channel].ptr);
          g_temp <<= 8;
          g_temp += temp;

          increment_ptr(channel);
          g_ret[channel] = g_ptr[channel];

          g_ptr[channel].segment = 0;
          while(g_temp >= SONG_DATA_SIZE)
          {
            g_temp -= SONG_DATA_SIZE;
            g_ptr[channel].segment++;
          }
          g_player_interface->memory_activate_segment(g_segment_list[g_ptr[channel].segment]);

          g_ptr[channel].ptr = (uint8_t *)(SONG_BASE_ADDRESS + g_temp);
          g_refprev[channel] = g_ptr[channel];
        }
        else if(data == 0xFE)
        {
          g_loop[channel] = g_ptr[channel];
        }
        else if(data == 0xFF)
        {
          g_ptr[channel] = g_loop[channel];
          g_player_interface->memory_activate_segment(g_segment_list[g_ptr[channel].segment]);
        }
      }
    }
  }

  for(uint8_t channel = 1; channel < MAX_NR_OF_CHANNELS; channel++)
  {
    if(g_keyoff[channel] != 0)
    {
      g_keyoff[channel] = 0;
      OPL_1_WRITE(0xB0 + channel, 0);
      OPL_2_WRITE(0xB0 + channel, 0);
    }

    if(g_volopl[channel] != g_volprev[channel])
    {
      g_volprev[channel] = g_volopl[channel];
      OPL_1_WRITE(0x43 + SSY_OPL2_OPERATOR_ORDER[channel], g_volopl[channel]);
      OPL_2_WRITE(0x43 + SSY_OPL2_OPERATOR_ORDER[channel], g_volopl[channel]);
    }

    for(uint8_t i = 0; i < NR_OF_REGS; i++)
    {
      if(g_opl_regs[channel][i] != g_opl_prev[channel][i])
      {
        g_opl_prev[channel][i] = g_opl_regs[channel][i];
        uint8_t reg = SSY_OPL2_INSTRUMENT_REGS[channel][i];
        uint8_t val = (reg >= 0xC0 && reg <= 0xC8) ? g_opl_regs[channel][i] | PAN_SETTING_LEFT : g_opl_regs[channel][i];
        OPL_1_WRITE(reg, val);
        val = (reg >= 0xC0 && reg <= 0xC8) ? g_opl_regs[channel][i] | PAN_SETTING_RIGHT : g_opl_regs[channel][i];
        OPL_2_WRITE(reg, val);
      }
    }

    if(g_pitch_2[channel] != g_pitch_1[channel])
    {
      g_pitch_1[channel] = g_pitch_2[channel];
      OPL_1_WRITE(0xA0 + channel, g_pitch_2[channel]);
      OPL_1_WRITE(0xB0 + channel, g_pitch_2[channel] >> 8);
      OPL_2_WRITE(0xA0 + channel, g_pitch_2[channel] + 1);
      OPL_2_WRITE(0xB0 + channel, g_pitch_2[channel] >> 8);
    }
  }

  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */

void increment_ptr(uint8_t channel)
{
  g_ptr[channel].ptr++;
  if(g_ptr[channel].ptr >= (uint8_t *)(SONG_BASE_ADDRESS + SONG_DATA_SIZE))
  {
    g_ptr[channel].ptr -= SONG_DATA_SIZE;
    g_ptr[channel].segment++;
    g_player_interface->memory_activate_segment(g_segment_list[g_ptr[channel].segment]);
  }
}
