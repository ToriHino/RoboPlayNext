/*
 * VGM: Video Game Music player implementation for RoboPlay
 */

#include <string.h>

#include "player_interface.h"
#include "vgm.h"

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
  return "Video Game Music (VGM) player V1.0 by RoboSoft";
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
  const char *deviceDescriptions[VGM_DEVICE_ID_CARD] =
  {
    "YM3526 OPL capture",
    "Y8950 MSX-AUDIO capture",
    "YM3812 OPL2 capture",
    "YM3812 OPL2 Dual capture",
    "YMF262 OPL3 capture",
    "YMF278B OPL4 capture",
    "YM2151 OPM capture",
    "K051649 SCC capture",
    "AY8910 PSG capture",
    "AY8930 EPSG capture",
    "SAA1099 capture"
  };
 
  return (char *)deviceDescriptions[g_device_type];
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
    return VGM_REPLAY_FREQ;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified VGM file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char *file_name)
{  
  g_player_interface->file_open(file_name);
  g_player_interface->file_read(&g_vgm_header, sizeof(VGM_HEADER));

  if (strncmp(&g_vgm_header.vgmIdent, VGM_HEADER_ID, 4))
  {
    g_player_interface->file_close();
    return false;
  }

  if(g_vgm_header.version < 0x151)
  {
    g_player_interface->file_close();
    return false;
  }

  g_device_type = VGM_DEVICE_ID_YM3526;
  g_clock = g_vgm_header.ym3526Clock;
  if(!g_clock)
  {
    g_device_type = VGM_DEVICE_ID_Y8950;
    g_clock = g_vgm_header.y8950Clock;
  }

  if(!g_clock)
  {
    g_device_type = VGM_DEVICE_ID_YM3812;
    g_clock = g_vgm_header.ym3812Clock;
    if(g_clock & VGM_DUAL_BIT) g_device_type = VGM_DEVICE_ID_YM3812_DUAL;
  }

  if(!g_clock)
  {
    g_device_type = VGM_DEVICE_ID_YMF262;
    g_clock = g_vgm_header.ymf262Clock;
  }

  if(!g_clock)
  {
    g_device_type = VGM_DEVICE_ID_YMF278B;
    g_clock = g_vgm_header.ymf278bClock;
  }

  if(!g_clock)
  {
    g_device_type = VGM_DEVICE_ID_YM2151;
    g_clock = g_vgm_header.ym2151Clock;
  }

  if(!g_clock)
  {
    g_device_type = VGM_DEVICE_ID_K051649;
    g_clock = g_vgm_header.k051649Clock;
  }

  if(!g_clock)
  {
    g_device_type = VGM_DEVICE_ID_AY8910;
    g_clock = g_vgm_header.ay8910Clock;
    if(g_clock && (g_vgm_header.ayType == 0x03)) g_device_type = VGM_DEVICE_ID_AY8930;
  }

  if(!g_clock)
  {
    g_device_type = VGM_DEVICE_ID_SAA1099;
    g_clock = g_vgm_header.saa1099Clock;
  }

  if(!g_clock)
  {
    g_player_interface->file_close();
    return false;
  }

  g_vgm_size = (g_vgm_header.gd3Offset > 0) ? g_vgm_header.gd3Offset - g_vgm_header.vgmDataOffset : g_vgm_header.eofOffset - g_vgm_header.vgmDataOffset;

  g_player_interface->file_seek(g_vgm_header.vgmDataOffset - 0x34, FILE_SEEK_START);

  g_segment_index = 0;
  g_segment_list[g_segment_index++] = g_player_interface->memory_get_initial_segment();

  uint32_t data_size = g_vgm_size;
  while(data_size > 0)
  {
    /* Segments are always filled completely, so every read starts at offset 0 */
    const uint16_t request = (data_size < SONG_DATA_SIZE) ? (uint16_t)data_size : SONG_DATA_SIZE;
    const uint16_t bytes_read = g_player_interface->file_read_to_segment(0, request);

    data_size -= bytes_read;

    /* Short read: truncated file, stop instead of looping forever */
    if(bytes_read < request) break;

    if(bytes_read == SONG_DATA_SIZE)
    {
      g_segment_list[g_segment_index] = g_player_interface->memory_allocate_segment();
      g_player_interface->memory_activate_segment(g_segment_list[g_segment_index++]);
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
void rewind(const int8_t subsong)
{
  /* No subsongs in this format */
  subsong;

  if(g_device_type == VGM_DEVICE_ID_YM3812_DUAL || g_device_type == VGM_DEVICE_ID_YMF262)
    g_player_interface->use_audio_type(AUDIO_TYPE_OPL3);
  else if(g_device_type == VGM_DEVICE_ID_YMF278B)
  {
    g_player_interface->use_audio_type(AUDIO_TYPE_OPL4_FM);
    g_player_interface->use_audio_type(AUDIO_TYPE_OPL4_WAVE);
  }
  else
    g_player_interface->use_audio_type(AUDIO_TYPE_OPL2);

  g_segment_index = 0;
  g_player_interface->memory_activate_segment(g_segment_list[g_segment_index]);
  g_song_data = SONG_BASE;

  g_delay_counter = 0;
  g_index_pointer = 0;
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
  if(g_delay_counter >= VGM_STEP_VALUE)
  {
      g_delay_counter -= VGM_STEP_VALUE;
  }

  while(g_delay_counter < VGM_STEP_VALUE)
  {
    if(g_index_pointer >= g_vgm_size)
    {
        return false;
    }

    uint8_t cmd = get_vgm_data();
    uint8_t port;
    uint8_t reg;
    uint8_t val;
    switch(cmd)
    {
      case CMD_OPL:
      case CMD_OPL1:
      case CMD_OPL2:
      case CMD_OPL3_PORT0:
        reg = get_vgm_data();
        val = get_vgm_data();
        if(reg != 2 && reg != 3 && reg != 4)
          OPL_1_WRITE(reg, val);
        break;
      case CMD_OPL2_2ND:
      case CMD_OPL3_PORT1:
        reg = get_vgm_data();
        val = get_vgm_data();
        if(reg != 2 && reg != 3 && reg != 4)
           OPL_2_WRITE(reg, val);
        break;
      case CMD_OPL4:
        port = get_vgm_data();
        reg = get_vgm_data();
        val = get_vgm_data();
        if(reg != 2 && reg != 3 && reg != 4)
        {
          (port == 0) ? OPL_1_WRITE(reg, val) : OPL_2_WRITE(reg, val);
        }
        break;
      case CMD_OPM:
        reg = get_vgm_data();
        val = get_vgm_data();
        if(reg != 0x14)
          OPM_WRITE(reg, val);
        break;
      case CMD_SCC:
        port = get_vgm_data();
        reg = get_vgm_data();
        val = get_vgm_data();
        switch(port)
        {
          case 0:
            SCC_WRITE(SCC_WAVEFORM + reg, val);
            break;
          case 1:
            SCC_WRITE(SCC_FREQUENCY + reg, val);
            break;
          case 2:
            SCC_WRITE(SCC_VOLUME + reg, val);
            break;
          case 3:
            SCC_WRITE(SCC_ON_OFF + reg, val);
            break;
        }
        break;
      case CMD_PSG:
        reg = get_vgm_data();
        val = get_vgm_data();
        PSG_1_WRITE(reg, val);
        break;
      case CMD_SA1099:
        reg = get_vgm_data();
        val = get_vgm_data();
        g_player_interface->write_saa1099_register(reg, val);
        break;
      case CMD_WAIT:
        g_delay_counter = get_vgm_data();
        g_delay_counter |= get_vgm_data() << 8;
        break;
      case CMD_WAIT_735:
        g_delay_counter = 735;
        break;
      case CMD_WAIT_882:
        g_delay_counter = 882;
        break;
      case CMD_DATA_END:
        g_index_pointer = g_vgm_size;
        break;
      default:
        if(cmd >= CMD_WAIT_N && cmd <= CMD_WAIT_N + 0xF)
        {
          g_delay_counter = (cmd & 0x0F) + 1;
        }
    }

    if(g_index_pointer >= g_vgm_size)
    {
      g_index_pointer = (g_vgm_header.loopOffset > 0) ? g_vgm_header.loopOffset : 0;

      g_song_data = SONG_BASE;
      g_song_data += (g_index_pointer % SONG_DATA_SIZE);
      g_segment_index = g_index_pointer / SONG_DATA_SIZE;
      g_player_interface->memory_activate_segment(g_segment_list[g_segment_index]);
    }
  }

  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */

uint8_t get_vgm_data(void)
{
  uint8_t data = *g_song_data++;
  if(g_song_data == (void*)(SONG_BASE_ADDRESS + SONG_DATA_SIZE))
  {
    g_song_data = SONG_BASE;
    g_player_interface->memory_activate_segment(g_segment_list[++g_segment_index]);
  }

  g_index_pointer++;

  return data;
}