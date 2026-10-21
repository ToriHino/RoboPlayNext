/*
 * ZSM: Commander X16 zsound player
 *
 * VERA PSG (16 voices) is emulated on the OPL4 FM section, the YM2151 stream goes to the OPM.
 */

#include <string.h>

#include "player_interface.h"
#include "zsm.h"

#define DATA_SEGMENT_BASE 0x8000
#define DATA_SEGMENT_SIZE 0x4000
#define READ_BUFFER       0xC000
#define READ_BUFFER_SIZE  0x1000


static uint32_t u24(const uint8_t *p)
{
  return ((uint32_t)p[2] << 16) | ((uint32_t)p[1] << 8) | p[0];
}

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
  return "Commander X16 zsound player V1.2 by RoboSoft Inc.";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
char* get_song_title(void)
{
  return "-";
}

/* =========================================================
 * Player interface: get_song_author
 *
 * Return the author of the currently loaded song.
 * ========================================================= */
char* get_song_author(void)
{
  return "-";
}

/* =========================================================
 * Player interface: get_song_description
 *
 * Return the description of the currently loaded song.
 * ========================================================= */
char* get_song_description(void)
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
  return g_refresh;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified SNG file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(char *const file_name)
{
  uint32_t data_size;
  uint32_t loop_offset;
  uint16_t page_left;
  uint16_t read_size;
  uint16_t bytes_read;
  uint8_t  segment;
  uint8_t *destination;

  g_has_loop = false;

  g_player_interface->file_open(file_name);

  if(g_player_interface->file_read(&g_header, sizeof(ZSM_HEADER)) != sizeof(ZSM_HEADER) ||
     g_header.magic_header[0] != 'z' || g_header.magic_header[1] != 'm')
  {
    g_player_interface->file_close();
    return false;
  }

  g_player_interface->use_audio_type(AUDIO_TYPE_OPM);
  g_player_interface->use_audio_type(AUDIO_TYPE_OPL3);

  g_refresh = g_header.tick_rate ? (float)g_header.tick_rate : 60.0f;

  // The music stream ends where the PCM block starts (or at the end of the file)
  data_size = u24(g_header.pcm_offset);
  if(data_size == 0)
    data_size = 0x400000UL;
  else if(data_size > sizeof(ZSM_HEADER))
    data_size -= sizeof(ZSM_HEADER);
  else
  {
    g_player_interface->file_close();
    return false;
  }

  // Segment 0 starts with room for the header, so a file offset maps directly
  // onto (offset / DATA_SEGMENT_SIZE, offset % DATA_SEGMENT_SIZE).
  g_segment_index = 0;
  g_segment_list[0] = g_player_interface->memory_allocate_segment();
  g_player_interface->memory_activate_segment(g_segment_list[0]);

  page_left = DATA_SEGMENT_SIZE - sizeof(ZSM_HEADER);
  destination = (uint8_t *)(DATA_SEGMENT_BASE + sizeof(ZSM_HEADER));

  while(data_size > 0)
  {
    if(page_left == 0)
    {
      // Out of list space: keep what we have, the stream just ends early
      if(g_segment_index == ZSM_MAX_SEGMENTS - 1)
        break;

      segment = g_player_interface->memory_allocate_segment();
      if(segment == 0)
      {
        g_player_interface->file_close();
        return false;
      }

      g_segment_list[++g_segment_index] = segment;
      g_player_interface->memory_activate_segment(segment);

      page_left = DATA_SEGMENT_SIZE;
      destination = (uint8_t *)DATA_SEGMENT_BASE;
    }

    read_size = (data_size < READ_BUFFER_SIZE) ? (uint16_t)data_size : READ_BUFFER_SIZE;
    if(read_size > page_left)
      read_size = page_left;

    // It's not possible to read directly to non-primary mapper memory segments,
    // so use a buffer inbetween.
    bytes_read = g_player_interface->file_read((void *)READ_BUFFER, read_size);
    if(bytes_read == 0)
      break;

    memcpy(destination, (void *)READ_BUFFER, bytes_read);

    data_size   -= bytes_read;
    destination += bytes_read;
    page_left   -= bytes_read;
  }

  g_player_interface->file_close();

  g_last_segment = g_segment_index;
  g_data_end = destination;

  // Nothing but the header: no stream to play
  if(g_last_segment == 0 && destination == (uint8_t *)(DATA_SEGMENT_BASE + sizeof(ZSM_HEADER)))
    return false;

  // Loop point: file offset of the stream position to continue from at the end
  loop_offset = u24(g_header.loop_point);
  if(ZSM_LOOP_COUNT > 0 && loop_offset >= sizeof(ZSM_HEADER))
  {
    uint32_t loop_segment = loop_offset / DATA_SEGMENT_SIZE;
    uint16_t loop_in_seg  = (uint16_t)(loop_offset % DATA_SEGMENT_SIZE);

    if(loop_segment < g_last_segment ||
       (loop_segment == g_last_segment && (uint8_t *)(DATA_SEGMENT_BASE + loop_in_seg) < g_data_end))
    {
      g_has_loop = true;
      g_loop_segment = (uint8_t)loop_segment;
      g_loop_offset = loop_in_seg;
    }
  }

  return true;
}

/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(int8_t subsong)
{
  uint8_t i;

  /* No subsongs in this format */
  (void)subsong;

  seek_to(0, sizeof(ZSM_HEADER));

  g_delay_counter = 0;
  g_loops_done = 0;
  g_freq_dirty = 0;
  g_key_dirty = 0;

  // Silence both chips: a song that ended (or was restarted) mid-note must not hang
  for(i = 0; i < NR_OF_PSG_CHANNELS; i++)
  {
    g_psg_channels[i].freq_low = 0;
    g_psg_channels[i].freq_high = 0;
    g_psg_channels[i].pan_volume = 0;
    g_psg_channels[i].wave_pulse_width = 0;

    g_opl_channels[i].wave = WAVEFORM_NONE;
    g_opl_channels[i].pulse_width = 0;
    g_opl_channels[i].volume = 0;
    g_opl_channels[i].pan = 0;
    g_opl_channels[i].fb_conn = 0;
    g_opl_channels[i].fnum_low = 0;
    g_opl_channels[i].blk_hi = 0;
    g_opl_channels[i].reg_a0 = 0;
    g_opl_channels[i].reg_b0 = 0;
    g_opl_channels[i].mod_tl = 0xFF;
    g_opl_channels[i].car_tl = 0xFF;

    opl_out(i, 0xA0 + g_chan_index[i], 0x00);
    opl_out(i, 0xB0 + g_chan_index[i], 0x00);
  }

  // OPM key-on register: slot mask 0 = all slots off
  for(i = 0; i < 8; i++)
    g_player_interface->write_opm_register(0x08, i);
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
  uint8_t data;

  if(g_delay_counter)
    g_delay_counter--;

  while(!g_delay_counter)
  {
    data = get_next_data_byte();

    if(data < 0x40)
      psg_write(data);
    else if(data == 0x40)
      ext_cmd();
    else if(data < ZSM_END_OF_DATA)
      fm_write(data);
    else if(data == ZSM_END_OF_DATA)
    {
      if(g_has_loop && g_loops_done < ZSM_LOOP_COUNT)
      {
        g_loops_done++;
        seek_to(g_loop_segment, g_loop_offset);
        continue;
      }

      flush_channels();
      return false;
    }
    else
      g_delay_counter = (data & 0x7F);
  }

  flush_channels();
  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */

void seek_to(uint8_t segment_index, uint16_t offset)
{
  g_segment_index = segment_index;
  g_player_interface->memory_activate_segment(g_segment_list[segment_index]);

  g_song_data = (uint8_t *)(DATA_SEGMENT_BASE + offset);
  g_song_limit = (segment_index == g_last_segment)
    ? g_data_end
    : (uint8_t *)(DATA_SEGMENT_BASE + DATA_SEGMENT_SIZE);
}

uint8_t get_next_data_byte(void)
{
  if(g_song_data == g_song_limit)
  {
    /* Ran out of data without an end marker (truncated file): act as if it was there */
    if(g_segment_index >= g_last_segment)
      return ZSM_END_OF_DATA;

    seek_to(g_segment_index + 1, 0);
  }

  return *g_song_data++;
}

void ext_cmd(void)
{
  /* Extension data (PCM / expansion chips) is skipped */
  uint8_t count = get_next_data_byte() & 0x3f;

  while(count--)
    get_next_data_byte();
}

void fm_write(uint8_t data)
{
  uint8_t count = data & 0x3f;
  uint8_t reg;
  uint8_t val;

  while(count--)
  {
    reg = get_next_data_byte();
    val = get_next_data_byte();

    g_player_interface->write_opm_register(reg, val);
  }
}

/* ---- VERA PSG -> OPL4 ---- */

void opl_out(uint8_t channel, uint8_t reg, uint8_t value)
{
  if(channel < 9)
    g_player_interface->write_opl_fm_register(reg, value);
  else
    g_player_interface->write_opl_fm_register_1(reg, value);
}

void write_c0(uint8_t channel)
{
  OPL_REGISTERS *o = &g_opl_channels[channel];

  opl_out(channel, 0xC0 + g_chan_index[channel], o->pan | o->fb_conn);
}

void psg_write(uint8_t data)
{
  uint8_t channel = data >> 2;
  uint8_t value = get_next_data_byte();
  uint16_t bit = (uint16_t)(1u << channel);

  ZSM_PSG_REGISTERS *p = &g_psg_channels[channel];
  OPL_REGISTERS *o = &g_opl_channels[channel];

  switch(data & 0x03)
  {
    case FREQUENCY_LOW:
      p->freq_low = value;
      g_freq_dirty |= bit;
      break;

    case FREQUENCY_HIGH:
      p->freq_high = value;
      g_freq_dirty |= bit;
      break;

    case PAN_VOLUME:
    {
      /* VERA: bit 7 = right, bit 6 = left. OPL4 0xC0: bit 5 = CHB (right), bit 4 = CHA (left) */
      uint8_t pan = (value & 0xC0) >> 2;

      p->pan_volume = value;
      o->volume = value & 0x3F;
      g_key_dirty |= bit;

      if(o->wave != WAVEFORM_NONE)
      {
        if(pan != o->pan)
        {
          o->pan = pan;
          write_c0(channel);
        }
        update_level(channel);
      }
      else
        o->pan = pan;

      break;
    }

    case WAVE_PULSE_WIDTH:
    {
      uint8_t wave = value & 0xC0;

      p->wave_pulse_width = value;
      o->pulse_width = value & 0x3F;

      if(wave != o->wave)
      {
        /* Key off while the operators are reprogrammed; update_frequency() keys on again */
        o->reg_b0 &= 0x1F;
        opl_out(channel, 0xB0 + g_chan_index[channel], o->reg_b0);

        select_wave(channel, wave);
        g_freq_dirty |= bit;
      }
      else if(wave == WAVEFORM_PULSE)
        update_level(channel);

      break;
    }
  }
}

void select_wave(uint8_t channel, uint8_t waveform)
{
  const WAVE_PATCH *p = &g_patch[waveform >> 6];
  OPL_REGISTERS *o = &g_opl_channels[channel];
  uint8_t op = g_op_offset[channel];

  o->wave = waveform;
  o->fb_conn = p->fb_conn;

  opl_out(channel, op + 0x20, p->mod_20);
  opl_out(channel, op + 0x60, p->mod_60);
  opl_out(channel, op + 0x80, p->mod_80);
  opl_out(channel, op + 0xE0, p->mod_e0);

  opl_out(channel, op + 0x23, p->car_20);
  opl_out(channel, op + 0x63, p->car_60);
  opl_out(channel, op + 0x83, p->car_80);
  opl_out(channel, op + 0xE3, p->car_e0);

  write_c0(channel);

  /* Force the levels to be written for the new instrument */
  o->mod_tl = 0xFF;
  o->car_tl = 0xFF;
  update_level(channel);
}

/* Writes the TL registers for the current waveform and VERA volume.
     pulse:         modulator TL = pulse width, carrier TL = level
     sawtooth/tri:  both operators are audible (additive), both follow the level
     noise:         carrier TL = level; the modulator depth (the "noisiness")
                    only follows the level at a quarter of the steps, as before */
void update_level(uint8_t channel)
{
  OPL_REGISTERS *o = &g_opl_channels[channel];
  uint8_t op = g_op_offset[channel];
  uint8_t tl;
  uint8_t mod_tl;

  if(o->wave == WAVEFORM_NONE)
    return;

  tl = g_vol_to_tl[o->volume] + g_wave_bias[o->wave >> 6];
  if(tl > 63)
    tl = 63;

  switch(o->wave)
  {
    case WAVEFORM_PULSE:
      mod_tl = g_pulse_width_tl[o->pulse_width];
      break;
    case WAVEFORM_NOISE:
      mod_tl = tl >> 2;
      break;
    default:
      mod_tl = tl;
      break;
  }

  if(mod_tl != o->mod_tl)
  {
    o->mod_tl = mod_tl;
    opl_out(channel, op + 0x40, mod_tl);
  }

  if(tl != o->car_tl)
  {
    o->car_tl = tl;
    opl_out(channel, op + 0x43, tl);
  }
}

/* Returns register 0xB0 (without key-on) in the high byte, 0xA0 in the low byte */
uint16_t vera_to_opl_freq(uint16_t fv)
{
  uint32_t product;
  uint16_t fnum;
  uint8_t  block = 0;
  uint8_t  shift;

  while(block < 7 && fv > g_block_limit[block])
    block++;

  /* fnum = fv * FNUM_BASE / 2^(12 + block), rounded. The first 8 bits of the
     shift are a constant shift, which is cheap on a Z80. */
  product = ((uint32_t)fv * (uint32_t)FNUM_BASE) >> 8;
  shift = 4 + block;
  fnum = (uint16_t)((product + (1UL << (shift - 1))) >> shift);

  if(fnum > 1023)
    fnum = 1023;

  return ((uint16_t)((block << 2) | (fnum >> 8)) << 8) | (fnum & 0xFF);
}

/* Brings OPL registers 0xA0 / 0xB0 of one channel in line with the VERA state.
   'recompute' is false when only volume or pan changed (no pitch conversion). */
void update_frequency(uint8_t channel, bool recompute)
{
  OPL_REGISTERS *o = &g_opl_channels[channel];
  ZSM_PSG_REGISTERS *p = &g_psg_channels[channel];
  uint16_t fv;
  uint16_t a0b0;
  uint8_t  b0;

  /* Not set up yet: select_wave() will mark the channel dirty again */
  if(o->wave == WAVEFORM_NONE)
    return;

  fv = ((uint16_t)p->freq_high << 8) | p->freq_low;

  if(recompute)
  {
    a0b0 = vera_to_opl_freq((o->wave == WAVEFORM_NOISE) ? NOISE_FV_DEFAULT : fv);
    o->fnum_low = (uint8_t)a0b0;
    o->blk_hi = (uint8_t)(a0b0 >> 8);
  }

  /* VERA is silent without volume, without pan (no output) and without frequency */
  b0 = o->blk_hi;
  if(o->volume && o->pan && fv)
    b0 |= 0x20;

  if(o->fnum_low != o->reg_a0)
  {
    o->reg_a0 = o->fnum_low;
    opl_out(channel, 0xA0 + g_chan_index[channel], o->reg_a0);
  }

  if(b0 != o->reg_b0)
  {
    o->reg_b0 = b0;
    opl_out(channel, 0xB0 + g_chan_index[channel], b0);
  }
}

/* Called once per tick, after all stream commands were processed: a low byte
   followed by a high byte of the same frequency causes one update, not two. */
void flush_channels(void)
{
  uint16_t freq_mask = g_freq_dirty;
  uint16_t any = freq_mask | g_key_dirty;
  uint8_t channel = 0;

  g_freq_dirty = 0;
  g_key_dirty = 0;

  while(any)
  {
    if(any & 1)
      update_frequency(channel, (freq_mask & 1) != 0);

    any >>= 1;
    freq_mask >>= 1;
    channel++;
  }
}