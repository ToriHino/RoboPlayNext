/*
 * TurboFM Compiled (TFC) player implementation for RoboPlay
 */

#include <string.h>

#include "opm.h"
#include "opm_frequency_to_key.h"

#include "player_interface.h"
#include "tfc.h"

/* =========================================================
 * RoboPlay player interface
 * ========================================================= */

/* =========================================================
 * Player interface: get_player_info
 *
 * Return a short string identifying this player implementation.
 * ========================================================= */
char* get_player_info(void)
{
  return "TurboFM Compiled player V1.1 by RoboSoft";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
char* get_song_title(void)
{
  return g_title;
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
char* get_song_author(void)
{
  return g_author;
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
char* get_song_description(void)
{
  return g_comment;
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
  return g_tfc_header->frequency;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified SNG file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(char *const file_name)
{  
  g_player_interface->file_open(file_name);
  g_player_interface->file_read_to_segment(0, SONG_DATA_SIZE);
  g_player_interface->file_close();

  g_tfc_header = (TFC_HEADER *)SONG_BASE_ADDRESS;
  g_data       = SONG_BASE;

  /* Check song signature */
  const uint8_t signature[] = { {'T', 'F', 'M', 'c', 'o', 'm'} };
  for(uint8_t i = 0; i < sizeof(signature); i++)
  {
    if(g_tfc_header->signature[i] != signature[i]) return false;
  }

  /* TFC files contain OPM register data */
  g_player_interface->use_audio_type(AUDIO_TYPE_OPM);

  /* Title, author, and comment are consecutive null-terminated strings. */
  g_title  = (char *)SONG_BASE_ADDRESS + sizeof(TFC_HEADER);
  g_author = g_title;
  while(*g_author) g_author++;
  g_author ++;
  g_comment = g_author;
  while(*g_comment) g_comment++;
  g_comment++;

  /* The frequency converter reads its logarithm table from page 3. */
  memcpy((uint8_t *)LOG2_TABLE, g_log2_table, sizeof(g_log2_table));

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

  for(uint8_t i = 0; i < NR_OF_CHANNELS; i++)
  {
    g_cursor[i] = (uint16_t)g_tfc_header->offsets[i];
    g_frequency[i] = 0x0;
    g_skip[i] = 0x0;

    g_repeat_frames[i] = 0;
    g_return_address[i] = 0;

    g_loop[i] = g_cursor[i];
  }

  /* Clear cached OPM channel state before programming the chip. */
  for(uint8_t i = 0; i < NR_OF_VOICES; i++)
  {
    g_rl_fb_connect[i] = 0;
    g_frequency_msb[i] = 0;
  }

  /* Enable left/right output on both banks of the split OPM chip. */
  g_channel_offset = CHANNEL_SPLIT;
  set_register(TFC_REG_CHANNEL_PAN, TFC_PAN_LEFT_FLAG);
  set_register(TFC_REG_CHANNEL_PAN_1, TFC_PAN_RIGHT_FLAG);
  set_register(TFC_REG_CHANNEL_PAN_2, TFC_PAN_LEFT_FLAG);

  g_channel_offset = 0;
  set_register(TFC_REG_CHANNEL_PAN, TFC_PAN_LEFT_FLAG | TFC_PAN_RIGHT_FLAG);
  set_register(TFC_REG_CHANNEL_PAN_1, TFC_PAN_LEFT_FLAG | TFC_PAN_RIGHT_FLAG);
  set_register(TFC_REG_CHANNEL_PAN_2, TFC_PAN_RIGHT_FLAG);

  g_player_interface->write_opm_register(OPM_REG_PMD_AMD, OPM_AMD_ENABLE);
  g_player_interface->write_opm_register(OPM_REG_PMD_AMD, OPM_PMD_ENABLE);
  g_player_interface->write_opm_register(
      OPM_REG_CONTROL_LFO_WAVEFORM, OPM_LFO_WAVEFORM_TRIANGLE);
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
  for(g_channel = 0; g_channel < NR_OF_CHANNELS; g_channel++)
  {
    g_channel_offset = (g_channel < CHANNEL_SPLIT) ? 0 : CHANNEL_SPLIT;

    if(g_skip[g_channel]) g_skip[g_channel]--;

    if(!g_skip[g_channel])
    {
      if(g_cursor[g_channel] = parse_frame_control(g_cursor[g_channel]))
      {
        /* Parse frame commands for one channel */
        g_cursor[g_channel] = parse_frame_commands(g_cursor[g_channel]);
      }
      else
      {
        g_cursor[g_channel] = g_loop[g_channel];
      }
    }
  }
  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */

/*
 * Reads a big-endian word from the song data and advances the stream cursor.
 */
static uint16_t read_uint16_be(uint16_t *cursor)
{
  uint16_t value = (uint16_t)g_data[(*cursor)++] << 8;
  value |= g_data[(*cursor)++];
  return value;
}

/*
 * Translates a TFC register write to the corresponding OPM operation.
 * TFC's LFO and key-on register encodings differ from OPM's native encoding.
 */
void set_register(uint8_t reg, uint8_t val)
{
  if(reg == TFC_REG_LFO)
  {
    g_player_interface->write_opm_register(OPM_REG_LFO_FREQUENCY, g_lfo_lut[val]);
    g_player_interface->write_opm_register(OPM_REG_KEY_ON,
        (val & OPM_KEY_CODE_MASK) |
        ((val & OPM_KEY_FRACTION_MASK) >> OPM_KEY_FRACTION_SHIFT));
  }
  if(reg == TFC_REG_KEY_ON)
  {
    g_player_interface->write_opm_register(OPM_REG_KEY_ON,
        (val & OPM_KEY_CODE_MASK) |
        ((val & OPM_KEY_FRACTION_MASK) >> OPM_KEY_FRACTION_SHIFT));
  }
  else if(reg < TFC_REG_OPERATOR_BASE) return;
  else if(reg < TFC_REG_OPERATOR_END) write_slots(reg, val);
  else if(reg >= TFC_REG_CHANNEL_BASE) write_channels(reg, val);
}

/*
 * Maps a TFC operator register number to the OPM operator register layout
 * and writes it to the current OPM bank.
 */
void write_slots(uint8_t reg, uint8_t val)
{
  uint8_t opm_reg = ((((reg - TFC_REG_OPERATOR_BASE) & TFC_OPERATOR_GROUP_MASK) << 1) |
                     (reg & TFC_OPERATOR_SLOT_MASK)) + OPM_REG_DETUNE_MULTIPLE;

  g_player_interface->write_opm_register( opm_reg + g_channel_offset, val );
}

/*
 * Handles TFC channel-register writes, including frequency conversion and
 * translation of feedback, connection, panning, and modulation settings.
 */
void write_channels(uint8_t reg, uint8_t val)
{
  if(reg < TFC_REG_CHANNEL_FREQUENCY_MSB)
  {
    opm_frequency2key(g_frequency_msb[reg - TFC_REG_CHANNEL_BASE + g_channel_offset], val);

    g_player_interface->write_opm_register(
        reg - TFC_REG_CHANNEL_BASE + OPM_REG_KEY_FRACTION + g_channel_offset, g_key_fraction);
    g_player_interface->write_opm_register(
        reg - TFC_REG_CHANNEL_BASE + OPM_REG_KEY_CODE + g_channel_offset, g_key_code);
  } 
  else if(reg < TFC_REG_CHANNEL_FREQUENCY_END)
  {     
    g_frequency_msb[reg - TFC_REG_CHANNEL_FREQUENCY_MSB + g_channel_offset] = val;
  }
  else if(reg < TFC_REG_CHANNEL_FEEDBACK) return;
  else if(reg < TFC_REG_CHANNEL_PAN)
  {
     /* Write FB connect */
     g_rl_fb_connect[reg - TFC_REG_CHANNEL_FEEDBACK + g_channel_offset] =
         (g_rl_fb_connect[reg - TFC_REG_CHANNEL_FEEDBACK + g_channel_offset] &
          OPM_CHANNEL_PAN_MASK) | (val & TFC_CHANNEL_DATA_MASK);

     g_player_interface->write_opm_register(
         reg - TFC_REG_CHANNEL_FEEDBACK + OPM_REG_FEEDBACK_CONNECTION + g_channel_offset,
         g_rl_fb_connect[reg - TFC_REG_CHANNEL_FEEDBACK + g_channel_offset]);
  }
  else if(reg < TFC_REG_CHANNEL_END)
  {
     /* Write PMS, AMS, LR */
     g_rl_fb_connect[reg - TFC_REG_CHANNEL_PAN + g_channel_offset] =
         g_rl_fb_connect[reg - TFC_REG_CHANNEL_PAN + g_channel_offset] &
         OPM_CHANNEL_FEEDBACK_MASK;
  
     if(val & TFC_PAN_LEFT_FLAG)
       g_rl_fb_connect[reg - TFC_REG_CHANNEL_PAN + g_channel_offset] |= OPM_PAN_LEFT_FLAG;
     if(val & TFC_PAN_RIGHT_FLAG)
       g_rl_fb_connect[reg - TFC_REG_CHANNEL_PAN + g_channel_offset] |= OPM_PAN_RIGHT_FLAG;

     g_player_interface->write_opm_register(
         reg - TFC_REG_CHANNEL_PAN + OPM_REG_PMS_AMS_PAN + g_channel_offset,
         val << TFC_PMS_AMS_SHIFT);
     g_player_interface->write_opm_register(
         reg - TFC_REG_CHANNEL_PAN + OPM_REG_FEEDBACK_CONNECTION + g_channel_offset,
         g_rl_fb_connect[reg - TFC_REG_CHANNEL_PAN + g_channel_offset]);
  }
}

/*
 * Consumes control bytes before the next frame command. The end marker
 * returns zero, the loop marker saves the next byte as the loop position,
 * and a repeat command redirects the cursor for the requested frame count.
 */
uint16_t parse_frame_control(uint16_t cursor)
{
  /* Handle repeat frames */
  if(g_repeat_frames[g_channel] && !--g_repeat_frames[g_channel])
  {
    cursor = g_return_address[g_channel];
    g_return_address[g_channel] = 0;
  }

  for(;;)
  {
    uint8_t cmd = GET_UINT8_T;

    if(cmd == 0x7F)       /* %01111111 */
      return 0;
    else if(cmd == 0x7E)  /* %01111110 */
    {
      /* SetLoop */
      g_loop[g_channel] = cursor;
      continue;
    }
    else if(cmd == 0xD0)  /* %11010000 */
    {
      /* Repeat frames */
      g_repeat_frames[g_channel] = GET_UINT8_T;
      const int16_t offset = GET_UINT16_T;
      g_return_address[g_channel] = cursor;

      return cursor + offset;
    }
    else
    {
      cursor--;
      return cursor;
    }
  }
}

/*
 * Reads and executes one frame command. Commands can reference frame data
 * by relative offset, skip upcoming frames, or slide the current frequency.
 */
uint16_t parse_frame_commands(uint16_t cursor)
{
  uint8_t cmd = GET_UINT8_T;

  if(cmd == 0xBF)     /* %10111111 */
  {
    int16_t offset = GET_UINT16_T;
    parse_frame_data(cursor + offset);
  }
  else if(cmd == 0xFF)  /* %11111111 */
  {
    uint8_t val = GET_UINT8_T;
    int16_t offset1 = -256 + val;

    parse_frame_data(cursor + offset1);
  }
  else if(cmd >= 0xE0)  /* %111ttttt */
  {
    g_skip[g_channel] = 256 - cmd;
  }
  else if(cmd >= 0xC0)  /* %110ddddd */
  {
    set_slide(cmd + TFC_REG_OPERATOR_BASE);
  }
  else cursor = parse_frame_data(cursor - 1);

  return cursor;
}

/*
 * Applies one frame's key state, optional frequency, and register writes.
 * The cursor is advanced as each encoded field is read.
 */
uint16_t parse_frame_data(uint16_t cursor)
{
  uint8_t data = GET_UINT8_T;

  if((data & 0xC0) != 0) set_key_off();

  if((data & 0x01) != 0)
  {
    const uint16_t frequency = GET_UINT16_T;
    set_frequency(frequency);
  }

  uint8_t regs = (data & 0x3E) >> 1;
  if(regs)
  {
    for(uint8_t i = 0; i < regs; i++)
    {
      uint8_t reg = GET_UINT8_T;
      uint8_t val = GET_UINT8_T;
      set_register(reg, val);
    }
  }

  if((data & 0x80) != 0) set_key_on();

  return cursor;
}

/*
 * Applies the encoded frequency slide to the current channel frequency.
 */
void set_slide(uint8_t slide)
{
  const uint16_t new_frequency = (g_frequency[g_channel] & 0xFF00) | ((g_frequency[g_channel] + slide) & 0xFF);
  set_frequency(new_frequency);
}

/*
 * Saves the channel frequency and writes it through the TFC-to-OPM register
 * conversion handled by set_register().
 */
void set_frequency(uint16_t frequency)
{
  g_frequency[g_channel] = frequency;
  set_register(TFC_REG_CHANNEL_FREQUENCY_MSB + g_channel - g_channel_offset, frequency >> 8);
  set_register(TFC_REG_CHANNEL_BASE + g_channel - g_channel_offset, frequency & 0xff);
}

/*
 * Sends a key-off command for the current channel.
 */
void set_key_off(void)
{
  set_register(TFC_REG_KEY_ON, g_channel);
}

/*
 * Sends a key-on command for the current channel.
 */
void set_key_on(void)
{
  set_register(TFC_REG_KEY_ON, OPM_KEY_ON_CHANNEL_MASK | g_channel);
}