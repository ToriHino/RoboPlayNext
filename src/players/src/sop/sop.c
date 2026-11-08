 /*
 * SOP: Note OPL3 Music Sequencer player implementation for RoboPlay
 */

#include <string.h>

#define READ_BUFFER       0xC000
#define READ_BUFFER_SIZE  0x1000

#include "player_interface.h"
#include "sop.h"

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
  return "Note OPL3 Music Sequencer player V1.2 by RoboSoft";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
const char* get_song_title(void)
{
  return g_sop_header.title;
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
  return g_sop_header.comment;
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
  return g_interval;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified SOP file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char *file_name)
{
  g_player_interface->use_audio_type(AUDIO_TYPE_OPL3);

  /* The volume table and the instruments live in their own segment */
  g_inst_vol_segment = g_player_interface->memory_get_initial_segment();
  g_player_interface->memory_activate_segment(g_inst_vol_segment);

  init_volume_table();

  g_player_interface->file_open(file_name);
  g_player_interface->file_read(&g_sop_header, sizeof(SOP_HEADER));
  if(strncmp(g_sop_header.signature,"sopepos", 7) != 0)
  {
    g_player_interface->file_close();
    return false;
  }

  if((g_sop_header.major_version != '\0') || (g_sop_header.minor_version != '\1'))
  {
    g_player_interface->file_close();
    return false;
  }

  if(g_sop_header.n_tracks > maxVoices || g_sop_header.n_insts > SOP_MAX_INSTS)
  {
    g_player_interface->file_close();
    return false;
  }

  if(!g_sop_header.basic_tempo) g_sop_header.basic_tempo = SOP_DEF_TEMPO;

  g_player_interface->file_read(g_channel_mode, g_sop_header.n_tracks);

  if(!load_sop_instruments() || !load_sop_track_data())
  {
    g_player_interface->file_close();
    return false;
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
  /* No subsongs for this format */
  subsong;

  /* Set default tempo */
  set_tempo(g_sop_header.basic_tempo);

  memset(ymbuf, 0, sizeof(ymbuf));

  for(uint8_t i = 0; i < maxVoices; i++)
  {
    g_voice_pitch_offset[i] = 0;
    g_voice_key_on[i] = 0;
    g_voice_note[i] = MID_C;
    g_voice_volume[i] = 0;
    g_ksl[i] = 0;
    g_ksl2[i] = 0;
    g_ksl2v[i] = 0;
    g_op4_mode[i] = 0;
    g_stereo[i] = 0x30;
  }

  g_op_mask = 0;

  for(uint8_t i = 0; i < g_sop_header.n_tracks + 1; i++)
  {
    SOP_TRK* t = &g_tracks[i];

    t->current_segment = t->start_segment;
    t->current_data = t->start_data;

    t->current_event = 0;
    t->dur = 0;

    g_player_interface->memory_activate_segment(t->current_segment);
    uint8_t lo = get_track_data(t);
    uint8_t hi = get_track_data(t);
    t->delay = lo | ((uint16_t)hi << 8);

    /* The first delay is one tick longer than stored (when it is not zero). */
    t->delay = t->delay ? t->delay + 1 : 1;

    if(g_channel_mode[i] == SOP_CHAN_4OP)
    {
      set_4op_mode(i, 1);
    }
  }

  memset(g_volume, 0, sizeof(g_volume));
  memset(g_last_volume, 0, sizeof(g_last_volume));
  g_master_volume = SOP_MAX_VOL;

  set_percussion_mode(g_sop_header.percussive);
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
  bool songEnd = true;
  uint8_t track_count = g_sop_header.n_tracks + 1;
  SOP_TRK* t = g_tracks;

  /* After every executed command the mapped segment is the track's current segment,
      so consecutive tracks in the same segment need no switch. */
  uint8_t active = NO_SEGMENT;

  for(uint8_t i = 0; i < track_count; i++, t++)
  {
    if(t->dur)
    {
      songEnd = false;
      if(!--t->dur) note_off(i);
    }

    if(t->current_event >= t->number_of_events) continue;
    songEnd = false;

    if(--t->delay == 0)
    {
      if(t->current_segment != active)
        g_player_interface->memory_activate_segment(t->current_segment);
      while(t->current_event < t->number_of_events)
      {
        execute_sop_command(i);
        if(t->current_event >= t->number_of_events) break;

        uint8_t lo = get_track_data(t);
        uint8_t hi = get_track_data(t);
        t->delay = lo | ((uint16_t)hi << 8);
        if(t->delay) break;
      }
      active = t->current_segment;
    }
  }

  return !songEnd;
}

/* =========================================================
 * Support functions
 * ========================================================= */

 /* Allocate the next event segment. Playback (get_track_data) relies on the event
   segments being consecutive, so refuse to load a song when they are not. */
static bool next_event_segment(uint8_t* segment)
{
  uint8_t next = g_player_interface->memory_allocate_segment();
  if(next != (uint8_t)(*segment + 1)) return false;

  *segment = next;
  g_player_interface->memory_activate_segment(next);
  return true;
}

void execute_sop_command(uint8_t track)
{
  SOP_TRK* t = &g_tracks[track];
  uint8_t value;

  uint8_t event = get_track_data(t);

  switch(event)
  {
    case SOP_EVNT_NOTE:
      uint8_t lo, hi;

      value = get_track_data(t);
      lo = get_track_data(t);
      hi = get_track_data(t);
      t->dur = lo | ((uint16_t)hi << 8);
      note_on(track, value);
      break;
    case SOP_EVNT_VOL:
      value = get_track_data(t);
      g_last_volume[track] = value;
      if(g_master_volume != SOP_MAX_VOL)
        value = (uint16_t)value * g_master_volume / SOP_MAX_VOL;
      if(value != g_volume[track])
      {
        set_voice_volume(track, value);
        g_volume[track] = value;
      }
      break;
    case SOP_EVNT_PITCH:
      value = get_track_data(t);
      set_voice_pitch(track, value);
      break;
    case SOP_EVNT_INST:
      value = get_track_data(t);
      if(value < g_sop_header.n_insts)
        set_voice_timbre(track, g_instruments[value].inst_data);
      break;
    case SOP_EVNT_PAN:
      value = get_track_data(t);
      set_stereo_pan(track, value);
      break;
    case SOP_EVNT_TEMPO:
      value = get_track_data(t);
      set_tempo(value);
      break;
    case SOP_EVNT_MVOL:
      value = get_track_data(t);
      g_master_volume = value;

      /* Switch to the volume table once for all tracks */
      g_player_interface->memory_activate_segment(g_inst_vol_segment);
      for(uint8_t i = 0; i < g_sop_header.n_tracks; i++)
      {
        if(g_master_volume != SOP_MAX_VOL)
          value = (uint16_t)g_last_volume[i] * g_master_volume / SOP_MAX_VOL;
        else
          value = g_last_volume[i];

        if(value != g_volume[i])
        {
          set_voice_volume_internal(i, value);
          g_volume[i] = value;
        }
      }
      g_player_interface->memory_activate_segment(t->current_segment);
      break;
  }

  t->current_event++;
}

void init_volume_table(void)
{
  uint8_t* p;

  g_volume_table = (uint8_t *)VOLUME_TABLE_BASE;
  p = g_volume_table;

  for(uint8_t i = 0; i < 64; i++)
  {
    uint16_t acc = (MAX_VOLUME + 1) / 2;
    for(uint8_t j = 0; j < 128; j++)
    {
      *p++ = (uint8_t)(acc >> LOG2_VOLUME);
      acc += i;
    }
  }
}

void set_tempo(uint8_t tempo)
{
  uint16_t t;

  if(!tempo) tempo = g_sop_header.basic_tempo;

  t = (uint16_t)tempo * g_sop_header.tick_beat;
  g_interval = (float)t / 60.0f;

  g_player_interface->update_refresh_rate();
}

bool load_sop_instruments(void)
{
  uint8_t* buffer = (uint8_t*)READ_BUFFER;

  g_player_interface->memory_activate_segment(g_inst_vol_segment);

  g_instruments = (SOP_INST*)INSTRUMENTS_BASE;
  for(uint8_t i = 0; i < g_sop_header.n_insts; i++)
  {
    uint8_t data_size;

    /* Use the read buffer inbetween, like the track data does */
    g_player_interface->file_read(buffer, 1+8+19);  // inst_type + shortName + longName
    memcpy(&g_instruments[i], buffer, 1+8+19);

    switch(g_instruments[i].inst_type)
    {
      case INSTRUMENT_TYPE_UNUSED:
        continue;
      case INSTRUMENT_TYPE_MELODY_4OP:
        data_size = INSTRUMENT_DATA_SIZE_4OP;
        break;
      default:
        data_size = INSTRUMENT_DATA_SIZE_2OP;
    }

    g_player_interface->file_read(buffer, data_size);
    memcpy(g_instruments[i].inst_data, buffer, data_size);
  }

  return true;
}

bool load_sop_track_data(void)
{
  uint32_t data_size = 0;
  uint16_t read_size = 0;
  uint16_t page_left  = SONG_DATA_SIZE;
  uint16_t bytes_read = 0;

  uint8_t* destination = (uint8_t *)SOP_EVNT_BASE;
  uint8_t  current_segment = g_player_interface->memory_allocate_segment();

  /* Event segments must be consecutive (see get_track_data) */
  g_player_interface->memory_activate_segment(current_segment);
  for(uint8_t i = 0; i < g_sop_header.n_tracks + 1; i++)
  {
    /* Allocate lazily: only when there really is data for a new segment */
    if(page_left == 0)
    {
      if(!next_event_segment(&current_segment)) return false;
      page_left = SONG_DATA_SIZE;
      destination = (uint8_t *)SOP_EVNT_BASE;
    }

    g_tracks[i].start_segment = current_segment;
    g_tracks[i].start_data = destination;

    g_player_interface->file_read(&g_tracks[i].number_of_events, sizeof(g_tracks[i].number_of_events));
    g_player_interface->file_read(&data_size, sizeof(data_size));

    while(data_size > 0)
    {
      if(page_left == 0)
      {
        if(!next_event_segment(&current_segment)) return false;
        page_left = SONG_DATA_SIZE;
        destination = (uint8_t *)SOP_EVNT_BASE;
      }

      read_size = (data_size < READ_BUFFER_SIZE) ? data_size : READ_BUFFER_SIZE;
      read_size = (read_size < page_left) ? read_size : page_left;

      /* It's not possible to read directly to non-primary mapper memory segments,
          so use a buffer inbetween. */
      bytes_read = g_player_interface->file_read((void*)READ_BUFFER, read_size);
      if(!bytes_read) return false;   /* truncated file */
      memcpy(destination, (void*)READ_BUFFER, bytes_read);

      data_size -= bytes_read;
      destination += bytes_read;
      page_left -= bytes_read;
    }
  }

  return true;
}

void write_opl_1(uint8_t addr, uint8_t value)
{
  if(addr >= 0xB0) ymbuf[addr - 0xB0] = value;
  g_player_interface->write_opl_fm_register(addr, value);
}

void write_opl_2(uint8_t addr, uint8_t value)
{
  if(addr >= 0xB0) ymbuf[YMB_SIZE - 0xB0 + addr] = value;
  g_player_interface->write_opl_fm_register_1(addr, value);
}

void set_4op_mode(uint8_t channel, uint8_t value)
{
  if(g_slot_x[channel + 20] <= 2)
  {
    uint8_t bit = (channel > 10) ? (uint8_t)(0x01 << (channel - 11 + 3)) : (uint8_t)(0x01 << channel);

    g_op4_mode[channel] = value;

    if(value)
      g_op_mask |= bit;
    else
      g_op_mask &= (uint8_t)~bit;

    write_opl_2(0x04, g_op_mask);
  }
}

void set_frequency(uint8_t voice, uint8_t note, int16_t pitch_offset, uint8_t keyOn)
{
  uint16_t fN;
  uint8_t semitone, hi;

  int16_t temp = pitch_offset + (((int16_t)note - 12) * NB_STEP_PITCH);

  if (temp < 0)
    temp = 0;
  else if (temp >= ((NB_NOTES << LOG_NB_STEP_PITCH) - 1))
    temp = (NB_NOTES << LOG_NB_STEP_PITCH) - 1;

  semitone = (uint8_t)(temp >> LOG_NB_STEP_PITCH);

  fN = g_fnum_table[((uint16_t)g_mod12[semitone] << LOG_NB_STEP_PITCH) + (temp & (NB_STEP_PITCH - 1))];
  hi = (uint8_t)(((fN >> 8) & 0x03) | (g_div12[semitone] << 2) | keyOn);

  if (voice <= 10)
  {
    write_opl_1(0xA0 + voice, (uint8_t)fN);
    write_opl_1(0xB0 + voice, hi);
  }
  else
  {
    write_opl_2(0xA0 + voice - 11, (uint8_t)fN);
    write_opl_2(0xB0 + voice - 11, hi);
  }
}

void set_percussion_mode(bool mode)
{
  g_percussion_mode = mode;

  if (g_percussion_mode) 
  {
    /* set the frequency for the last 4 percussion voices */
    g_voice_note[TOM] = SOP_TOM_PITCH;
    g_voice_pitch_offset[TOM] = 0;
    set_frequency(TOM, g_voice_note[TOM], 0, 0);

    g_voice_note[SD] = SOP_SD_PITCH;
    g_voice_pitch_offset[SD] = 0;
    set_frequency(SD, g_voice_note[SD], 0, 0);
  }

  write_opl_1(0xBD, (g_percussion_mode ? 0x20 : 0));
}

void note_on(uint8_t channel, uint8_t pitch)
{
  if(g_percussion_mode && channel >= BD && channel <= HIHAT)
  {
    if(channel == BD)
    {
      g_voice_note[BD] = pitch;
      set_frequency(BD, g_voice_note[BD], g_voice_pitch_offset[BD], 0);
    }
    else
    {
      if(channel == TOM && g_voice_note[TOM] != pitch)
      {
        g_voice_note[SD] = (g_voice_note[TOM] = pitch) + TOM_TO_SD;
        set_frequency(TOM, g_voice_note[TOM], 0, 0);
        set_frequency(SD, g_voice_note[SD], 0, 0);
      }
    }
    write_opl_1(0xBD, ymbuf[0x0D] | (0x10 >> (channel - BD)));
  }
  else
  {
    g_voice_note[channel] = pitch;
    g_voice_key_on[channel] = 0x20;

    set_frequency(channel, pitch, g_voice_pitch_offset[channel], 0x20);
  }
}

void note_off(uint8_t channel)
{
  g_voice_key_on[channel] = 0;

  if(g_percussion_mode && channel >= BD && channel <= HIHAT)
    write_opl_1(0xBD, ymbuf[0x0D] & (0xFF - (0x10 >> (channel -BD))));
  else
  {
    if(channel < HIHAT)
      write_opl_1(0xB0 + channel, ymbuf[channel] & 0xDF);
    else
      write_opl_2(0xB0 - 11 + channel, ymbuf[channel - 11 + YMB_SIZE] & 0xDF);
  }
}

/* Register of the (carrier) operator total level for a voice. The 4-op slave voices
   (chan + 3) use the same table positions in percussion and melodic mode. */
static uint8_t volume_register(uint8_t chan)
{
  if(chan >= 11) return vol_reg[chan - 11];
  return g_percussion_mode ? vol_reg[chan + 11] : vol_reg[chan];
}

/* Write one total-level register: attenuate with the pre-calculated volume table
   and keep the KSL bits */
static void write_total_level(uint8_t chan, uint8_t reg, uint8_t ksl, uint8_t vol)
{
  uint8_t data = (ksl & 0xC0) | (63 - g_volume_table[((uint16_t)(63 - (ksl & 0x3F)) << 7) + vol]);

  if(chan >= 11)
    write_opl_2(reg, data);
  else
    write_opl_1(reg, data);
}

/* Must be called with the volume/instrument segment mapped */
void set_voice_volume_internal(uint8_t chan, uint8_t vol)
{
  uint8_t c;

  if (chan > 2 && g_op4_mode[chan - 3])
      return;

  if (vol > MAX_VOLUME)
      vol = MAX_VOLUME;

  g_voice_volume[chan] = vol;

  if (g_ksl2v[chan])
  {
    write_total_level(chan, volume_register(chan) - 3, g_ksl2[chan], vol);

    if (g_op4_mode[chan])
    {
      c = chan + 3;
      write_total_level(c, volume_register(c), g_ksl[c], vol);

      if (g_ksl2v[c])
        write_total_level(c, volume_register(c) - 3, g_ksl2[c], vol);
    }
    else
      write_total_level(chan, volume_register(chan), g_ksl[chan], vol);
  }
  else
  {
    if (g_op4_mode[chan])
    {
      c = chan + 3;
      write_total_level(c, volume_register(c), g_ksl[c], vol);

      if (g_ksl2v[c])
        write_total_level(chan, volume_register(chan), g_ksl[chan], vol);
    }
    else
      write_total_level(chan, volume_register(chan), g_ksl[chan], vol);
  }
}

void set_voice_volume(uint8_t chan, uint8_t vol)
{
  if (chan > 2 && g_op4_mode[chan - 3])
    return;

  g_player_interface->memory_activate_segment(g_inst_vol_segment);
  set_voice_volume_internal(chan, vol);
  g_player_interface->memory_activate_segment(g_tracks[chan].current_segment);
}

void send_instrument(uint16_t base_addr, uint8_t* value, bool mode)
{
  uint8_t addr = (uint8_t)base_addr;

  if(!mode)
  {
    for(uint8_t i = 0; i < 4; i++)
    {
      write_opl_1(addr, *value++);
      addr += 0x20;
    }
    write_opl_1(addr + 0x40, (*value) & 0x07);
  }
  else
  {
    for(uint8_t i = 0; i < 4; i++)
    {
      write_opl_2(addr, *value++);
      addr += 0x20;
    }
    write_opl_2(addr + 0x40, (*value) & 0x07);
  }
}

/* Must be called with the volume/instrument segment mapped */
void set_voice_timbre_internal(uint8_t chan, uint8_t* array)
{
  uint8_t reg, slot, connection;

  slot = g_percussion_mode ? g_slot_x[chan + 20] : g_slot_x[chan];
  connection = array[5] & 0x0F;

  if (chan > 10) 
  {
    reg = chan + 0xC0 - 11;

    write_opl_2(reg, 0);

    send_instrument(0x20 + slot, array, true);
    send_instrument(0x23 + slot, &array[6], true);

    if (g_op4_mode[chan]) {
      write_opl_2(reg + 3, 0);

      send_instrument(0x28 + slot, &array[11], true);
      send_instrument(0x2B + slot, &array[17], true);

      g_ksl[chan + 3] = array[18];
      g_ksl2[chan + 3] = array[12];
      g_ksl2v[chan + 3] = array[16] & 1;

      write_opl_2(reg + 3, (array[16] & 0x0F) | g_stereo[chan]);
    }

    g_ksl[chan] = array[7];
    g_ksl2[chan] = array[1];
    g_ksl2v[chan] = array[5] & 1;

    set_voice_volume_internal(chan, g_voice_volume[chan]);
    write_opl_2(reg, connection | g_stereo[chan]);
  } 
  else 
  {
    if (chan > 8)
      reg = 0xC0 + 17 - chan;
    else
      reg = chan + 0xC0;

    write_opl_1(reg, 0);

    send_instrument(0x20 + slot, array, false);

    if (g_percussion_mode && chan > BD)
    {
      g_ksl[chan] = array[1];
      g_ksl2v[chan] = 0;
    }
    else
    {
      send_instrument(0x23 + slot, &array[6], false);

      g_ksl[chan] = array[7];
      g_ksl2[chan] = array[1];
      g_ksl2v[chan] = array[5] & 1;
    }

    if (g_op4_mode[chan]) 
    {
      write_opl_1(reg + 3, 0);

      send_instrument(0x28 + slot, &array[11], false);
      send_instrument(0x2B + slot, &array[17], false);

      g_ksl[chan + 3] = array[18];
      g_ksl2[chan + 3] = array[12];
      g_ksl2v[chan + 3] = array[16] & 1;

      write_opl_1(reg + 3, (array[16] & 0x0F) | g_stereo[chan]);
    }

    set_voice_volume_internal(chan, g_voice_volume[chan]);
    write_opl_1(reg, connection | g_stereo[chan]);
  }
}

void set_voice_timbre(uint8_t chan, uint8_t* array)
{
  if (chan > 2 && g_op4_mode[chan - 3])
    return;

  g_player_interface->memory_activate_segment(g_inst_vol_segment);
  set_voice_timbre_internal(chan, array);
  g_player_interface->memory_activate_segment(g_tracks[chan].current_segment);
}

void set_stereo_pan(uint8_t chan, uint8_t value)
{
  static const uint8_t PAN[] = { 0xA0, 0x30, 0x50 };
  const uint8_t* shadow = (chan >= 11) ? &ymbuf[YMB_SIZE] : ymbuf;
  bool output3 = false;
  uint8_t addr = 0;
  uint8_t data;

  if(value > 2) value = 1;
  value = PAN[value];
  g_stereo[chan] = value;

  if(chan < 9) addr = chan;
  else
  {
    if(chan < 11) addr = 17 - chan;
    else
    {
      addr = chan - 11;
      output3 = true;
    }
  }

  value |= shadow[addr + 0x10] & 0x0F;

  if(g_op4_mode[chan])
  {
    data = (value & 0xF0) | (shadow[addr + 0x13] & 0x0F);
    (output3) ? write_opl_2(addr + 0xC3, data) : write_opl_1(addr + 0xC3, data);
  }
  (output3) ? write_opl_2(addr + 0xC0, value) : write_opl_1(addr + 0xC0, value);
}

void set_voice_pitch(uint8_t chan, uint8_t pitch)
{
  /* Convert once here instead of at every note on:
      (pitch - 100) / 3.125, truncated towards zero, == (pitch - 100) * 8 / 25 */
  int16_t offset = (((int16_t)pitch - 100) * 8) / 25;

  g_voice_pitch_offset[chan] = offset;

  if(!g_percussion_mode || chan <= BD || chan > HIHAT)
  {
    set_frequency(chan, g_voice_note[chan], offset, g_voice_key_on[chan]);
  }
}

uint8_t get_track_data(SOP_TRK* t)
{
  uint8_t data = *(t->current_data++);

  if(t->current_data == (uint8_t *)SOP_EVNT_END)
  {
    t->current_segment++;
    g_player_interface->memory_activate_segment(t->current_segment);
    t->current_data = (uint8_t*)SOP_EVNT_BASE;
  }
  return data;
}