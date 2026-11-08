 /*
 * MBM: MoonBlaster player implementation for RoboPlay
 */

#include <string.h>

#include "player_interface.h"
#include "opl.h"
#include "opll.h"
#include "mbm.h"

#define READ_BUFFER      0xC000
#define READ_BUFFER_SIZE 0x1000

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
  return "MoonBlaster player V1.2 by RoboSoft Inc.";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
const char* get_song_title(void)
{
  return g_mbm_header.track_name;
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
  if(g_mbm_header.sustain & 0x20)
    return "MB1.4: 9CH MSX-AUDIO + 6CH MSX-MUSIC + PERCUSSION";
  else
    return "MB1.4: 9CH MSX-AUDIO + 9CH MSX-MUSIC";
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
 * Loads the specified MBM file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char * file_name)
{
  g_player_interface->use_audio_type(AUDIO_TYPE_OPL1);
  g_player_interface->use_audio_type(AUDIO_TYPE_ADPCM);
  g_player_interface->use_audio_type(AUDIO_TYPE_OPLL);
  g_player_interface->use_audio_type(AUDIO_TYPE_PSG);

  g_player_interface->file_open(file_name);

  /* Check for USER or EDIT mode */
  bool edit_mode = false;
  g_player_interface->file_read(&g_mbm_header.song_length, sizeof(g_mbm_header.song_length));
  if(g_mbm_header.song_length == 0xFF) edit_mode = true;

  if(edit_mode)
    g_player_interface->file_read(&g_mbm_header, sizeof(MBM_HEADER));
  else
     g_player_interface->file_read(&g_mbm_header.id, sizeof (MBM_HEADER) - sizeof(g_mbm_header.song_length));

  g_mbm_header.track_name[40] = '\0';

  g_player_interface->file_read(SONG_BASE, SONG_DATA_SIZE);

  g_position_table = SONG_BASE;

  if(edit_mode)
    g_patterns = (uint8_t **)(SONG_BASE_ADDRESS + 201);
  else
    g_patterns = (uint8_t **)(SONG_BASE_ADDRESS + g_mbm_header.song_length + 1);

  g_player_interface->file_close();

  /* Try to load a sample kit  */
  g_play_samples = load_sample_kit(file_name);

  /* Start with refresh of 60Hz */
  g_refresh = 60.0;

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

  g_psg_count = 0;

  g_player_interface->write_opl_fm_register(0xBD, g_mbm_header.sustain & 0xC0);

  /* Default sample delta-N (0x51F0) and level, so a sample without frequency / volume has defined values */
  g_player_interface->write_adpcm_register(0x10, 0xF0);
  g_player_interface->write_adpcm_register(0x11, 0x51);
  g_player_interface->write_adpcm_register(0x12, 0xFF);

  for(uint8_t i = 0; i < STEREO_SETTING_SIZE; i++)
      g_stereo_settings[i] = g_mbm_header.channel_chip_set[i];

  for(uint8_t i = 0; i < NR_OF_CHANNELS; i++)
  {
    g_mbm_status_table[i].frequency_mode = FREQUENCY_MODE_NORMAL;
    g_mbm_status_table[i].pitch_bend_value = 0;
    g_mbm_status_table[i].reverb_value = g_mbm_header.start_reverb[i];

    update_instrument_audio(i, g_mbm_header.start_instruments_audio[i]);
    if(i < FIRST_DRUM_CHANNEL || !(g_mbm_header.sustain & 0x20))
      update_instrument_music(i, g_mbm_header.start_instruments_music[i]);
  }

  /* Rhythm mode off */
  g_player_interface->write_opll_fm_register(OPLL_REG_RHYTHM_MODE, 0x00);

  if(g_mbm_header.sustain & 0x20)
  {
    /* Rhythm volumes (BD, SD/HH, TOM/CYM) in 0x36 - 0x38 and the frequencies of drum set 1 */
    for(uint8_t i = 0; i < NR_OF_DRUM_CHANNELS; i++)
      g_player_interface->write_opll_fm_register(OPLL_REG_INST_VOLUME(FIRST_DRUM_CHANNEL + i), g_mbm_header.drum_volumes_music[i]);

    update_drum_set_music(1);
  }

  g_transpose_value = DEFAULT_TRANSPOSE;

  g_speed       = g_mbm_header.start_tempo;
  g_speed_count = 0;
  
  g_position = MAX_POSITION;
  g_step     = MAX_STEP;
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
  handle_psg();
  handle_frequency_mode();

  g_speed_count++;
  if(g_speed_count >= g_speed)
  {
    g_speed_count = 0;

    /* Play next step line */
    for(uint8_t i = 0; i < NR_OF_CHANNELS; i++)
    {
      if(g_step_buffer[i])
      {
        if(g_step_buffer[i] <= NOTE_ON)
          note_on_event(i);
        else if(g_step_buffer[i] == NOTE_OFF)
          note_off_event(i);
        else if(g_step_buffer[i] < VOLUME_CHANGE)
          instrument_change_event(i);
        else if(g_step_buffer[i] < STEREO_SET)
          volume_change_event(i);
        else if(g_step_buffer[i] < NOTE_LINK)
          stereo_change_event(i);
        else if(g_step_buffer[i] < PITCH)
          note_link_event(i);
        else if(g_step_buffer[i] < BRIGHTNESS_NEGATIVE)
          pitch_event(i);
        else if(g_step_buffer[i] < REVERB)
          brightness_negative_event(i);
        else if(g_step_buffer[i] < BRIGHTNESS_POSITIVE)
          reverb_change_event(i);
        else if(g_step_buffer[i] < SUSTAIN)
          brightness_positive_event(i);
        else if(g_step_buffer[i] == SUSTAIN)
          sustain_event(i);
        else modulation_event(i);
      }
    }

    /* Play sample kit (only when the sample bit is set in the drum channel chip setting) */
    if(g_play_samples && (g_stereo_settings[SAMPLE_CHANNEL] & CHANNEL_AUDIO))
    {
      uint8_t frequency = g_step_buffer[9];
      uint8_t volume = g_step_buffer[10];
      uint8_t sample_number = g_step_buffer[11] >> 4;

      play_sample(frequency, volume, sample_number);
    }

    /* Play FM / PSG drum */
    music_play_drum();

    /* Handle command channel */
    if(g_step_buffer[COMMAND_CHANNEL])
    {
      if(g_step_buffer[COMMAND_CHANNEL] <= COMMAND_TEMPO)
        tempo_command();
      else if(g_step_buffer[COMMAND_CHANNEL] == COMMAND_PATTERN_END)
        pattern_end_command();
      else if(g_step_buffer[COMMAND_CHANNEL] < COMMAND_STATUS_BYTE)
        drum_set_music_command();
      else if(g_step_buffer[COMMAND_CHANNEL] < COMMAND_TRANSPOSE)
        status_byte_command();
      else
        transpose_command();
    }
  }
  else
  {
    if(g_speed_count == (g_speed - 1))
    {
      g_step++;
      if(g_step > MAX_STEP)
      {
        g_step = 0;
        next_song_position();
      }

      /* Decrunch next step line */
      uint8_t c = 0;
      do
      {
        uint8_t value = *g_pattern_data++;
        if(value >= 0xF3)
        {
          for(uint8_t j = 0; j < (value - 0xF2); j++)
            g_step_buffer[c++] = 0;
        }
        else
          g_step_buffer[c++] = value;
      } while(c < STEP_BUFFER_SIZE);


      for(uint8_t i = 0; i < STEP_BUFFER_SIZE; i++)
      {
        if(g_step_buffer[i] && g_step_buffer[i] <= NOTE_ON)
        {
          g_mbm_status_table[i].frequency_mode = FREQUENCY_MODE_NORMAL;
          if(is_audio_channel_active(i))
            play_event(i, &g_mbm_status_table[i].audio);
          if(is_music_channel_active(i))
            play_event_music(i, &g_mbm_status_table[i].music);
        }
      }
    }
  }

  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */


/* Write the frequency registers of an MSX-MUSIC (OPLL) channel */
static void write_music_frequency(const uint8_t channel, const uint8_t low, const uint8_t high)
{
  g_player_interface->write_opll_fm_register(OPLL_REG_FNUM_LOW(channel), low);
  g_player_interface->write_opll_fm_register(OPLL_REG_KEYON_BLOCK(channel), high);
}

void next_song_position(void)
{
  if(g_position < g_mbm_header.song_length)
  {
      g_position++;
  }
  else
  {
    if(g_mbm_header.loop_position != MAX_POSITION && g_position != MAX_POSITION)
      g_position = g_mbm_header.loop_position;
    else
      g_position = 0;
  }

  g_pattern_data = g_patterns[g_position_table[g_position] - 1] + SONG_BASE_ADDRESS - sizeof(MBM_HEADER);
}

bool is_audio_channel_active(uint8_t channel)
{
  bool active = (g_stereo_settings[channel] & CHANNEL_AUDIO);

  return active;
}

bool is_music_channel_active(uint8_t channel)
{
  bool active = (g_stereo_settings[channel] & CHANNEL_MUSIC);;

  if(g_mbm_header.sustain & 0x20)
    active = active && (channel < FIRST_DRUM_CHANNEL);

  return active;
}

void tempo_command(void)
{
  g_speed = (COMMAND_TEMPO + 2) - g_step_buffer[COMMAND_CHANNEL];
}

void pattern_end_command(void)
{
  g_step = MAX_STEP;
}

void drum_set_music_command(void)
{
  uint8_t value = g_step_buffer[COMMAND_CHANNEL] - COMMAND_DRUM_SET_MUSIC + 1;
  update_drum_set_music(value);
}

void status_byte_command(void)
{
  /* Status byte updates not used */
}

void transpose_command(void)
{
  g_transpose_value = g_step_buffer[COMMAND_CHANNEL] - (55 - 48);
}

void handle_psg(void)
{
  if(g_psg_count)
  {
    g_psg_count--;
    if(!g_psg_count)
    {
      g_psg_volume = 0;
      g_player_interface->write_psg_register(0x07, 0xBF);
      g_player_interface->write_psg_register(0x08, 0x00);
    }
    else
    {
      g_psg_volume -= 2;
      g_player_interface->write_psg_register(0x08, g_psg_volume);
    }
  }
}

void handle_frequency_mode(void)
{
  for(uint8_t i = 0; i < NR_OF_CHANNELS; i++)
  {      
    if(g_mbm_status_table[i].frequency_mode == FREQUENCY_MODE_PITCH_BEND)
      handle_pitch_bend(i);
    else if(g_mbm_status_table[i].frequency_mode >= FREQUENCY_MODE_MODULATION)
      handle_modulation(i);
  }
}

void handle_pitch_bend(const uint8_t channel)
{
  if(is_audio_channel_active(channel))
  {
    MBM_NOTE_DATA *audio = &g_mbm_status_table[channel].audio;
    int8_t   bend      = g_mbm_status_table[channel].pitch_bend_value;
    uint8_t  old_high  = audio->last_frequency_high;
    uint16_t frequency = (uint16_t)(int16_t)bend;

    frequency <<= 1;
    frequency += ((uint16_t)old_high << 8) + audio->last_frequency_low;

    uint8_t high = frequency >> 8;
    if(bend >= 0)
      high |= old_high & 0x02;
    else if(!(high & 0x02))
      high -= 2;

    audio->last_frequency_low  = frequency & 0xFF;
    audio->last_frequency_high = high;

    uint8_t reg = g_audio_register_data[channel].frequency_register;
    g_player_interface->write_opl_fm_register(reg, audio->last_frequency_low);

    reg += 0x10;
    g_player_interface->write_opl_fm_register(reg, audio->last_frequency_high);
  }

  if(is_music_channel_active(channel))
  {
    MBM_NOTE_DATA *music = &g_mbm_status_table[channel].music;
    int8_t   bend      = g_mbm_status_table[channel].pitch_bend_value;
    uint8_t  old_high  = music->last_frequency_high;
    uint16_t frequency = (uint16_t)(int16_t)bend;
    uint8_t  extra;

    frequency += ((uint16_t)old_high << 8) + music->last_frequency_low;

    uint8_t high = frequency >> 8;
    if(bend >= 0)
    {
      extra = old_high & 0x01;
    }
    else
    {
      if(!(high & 0x01)) high--;
      extra = 0;
    }

    music->last_frequency_low  = frequency & 0xFF;
    music->last_frequency_high = high | extra;

    write_music_frequency(channel, music->last_frequency_low, music->last_frequency_high);
  }   
}

void handle_modulation(const uint8_t channel)
{
  int16_t modulation_value = (g_modulation_values[g_mbm_status_table[channel].frequency_mode - FREQUENCY_MODE_MODULATION]);

  if(is_audio_channel_active(channel))
  {
    uint16_t frequency = (g_mbm_status_table[channel].audio.last_frequency_high << 8) + 
                          g_mbm_status_table[channel].audio.last_frequency_low;

    /* modmm doubles the modulation value for the OPL F-number */
    frequency += modulation_value * 2;

    g_mbm_status_table[channel].audio.last_frequency_low = frequency & 0xFF;
    g_mbm_status_table[channel].audio.last_frequency_high = frequency >> 8;

    uint8_t reg  = g_audio_register_data[channel].frequency_register;
    g_player_interface->write_opl_fm_register(reg, g_mbm_status_table[channel].audio.last_frequency_low);

    reg += 0x10;
    g_player_interface->write_opl_fm_register(reg, g_mbm_status_table[channel].audio.last_frequency_high);
  }

  if(is_music_channel_active(channel))
  {
    uint16_t frequency = (g_mbm_status_table[channel].music.last_frequency_high << 8) + 
                          g_mbm_status_table[channel].music.last_frequency_low;

    frequency += modulation_value;

    g_mbm_status_table[channel].music.last_frequency_low = frequency & 0xFF;
    g_mbm_status_table[channel].music.last_frequency_high = frequency >> 8;

    write_music_frequency(channel, g_mbm_status_table[channel].music.last_frequency_low,
                                   g_mbm_status_table[channel].music.last_frequency_high);
  }

  g_mbm_status_table[channel].frequency_mode++;
  if(g_mbm_status_table[channel].frequency_mode >= FREQUENCY_MODE_MODULATION + sizeof(g_modulation_values))
    g_mbm_status_table[channel].frequency_mode = FREQUENCY_MODE_MODULATION;
}

void update_instrument_audio(uint8_t channel, uint8_t instrument)
{
  g_mbm_status_table[channel].audio.last_instrument = instrument;

  uint8_t *instrument_data = g_mbm_header.voice_data_audio[instrument - 1];
  g_mbm_status_table[channel].audio.brightness = instrument_data[2];

  instrument_data[AUDIO_INSTRUMENT_DATA_SIZE - 1] = (instrument_data[AUDIO_INSTRUMENT_DATA_SIZE - 1] & 0x0F);
  for(uint8_t j = 0; j < AUDIO_INSTRUMENT_DATA_SIZE; j++)
  {
    uint8_t reg  = g_instrument_registers[channel][j];
    uint8_t data = instrument_data[j];

    if(reg > 0xC5 && (g_mbm_header.sustain & 0x20))
    {
      uint8_t feedback = (data & 0x0E) >> 1;

      if(feedback > 4) feedback = 4;
      data &= 0xF1;
      data |= (feedback << 1);
    }
    g_player_interface->write_opl_fm_register(reg, data);
  }  
}

void update_instrument_music(uint8_t channel, uint8_t instrument_index)
{
  uint8_t instrument = g_mbm_header.instrument_list_music[instrument_index - 1].instrument;
  uint8_t volume     = g_mbm_header.instrument_list_music[instrument_index - 1].volume;

  g_mbm_status_table[channel].music.last_instrument = instrument;

  if(instrument >= FIRST_CUSTOM_INSTRUMENT)
  {
    /* Original instrument: 8 bytes that go straight into the OPLL custom instrument registers 0 - 7 */
    const uint8_t *data = g_mbm_header.original_instrument_data[(instrument - FIRST_CUSTOM_INSTRUMENT) % NR_OF_CUSTOM_INSTRUMENTS];

    g_mbm_status_table[channel].music.brightness = data[2];

    for(uint8_t i = 0; i < MUSIC_INSTRUMENT_LENGTH; i++)
        g_player_interface->write_opll_fm_register(i, data[i]);

    /* Instrument 0 is the custom instrument */
    instrument = 0;
  }

  g_player_interface->write_opll_fm_register(OPLL_REG_INST_VOLUME(channel), (instrument << 4) + volume);
}

void update_drum_set_music(uint8_t drum_set)
{
  /* The drum frequencies are written as is (low, high) to channels 7 - 9 (OPLL 0x16 - 0x18 / 0x26 - 0x28) */
  for(uint8_t i = FIRST_DRUM_CHANNEL; i < NR_OF_CHANNELS; i++)
  {
    uint16_t frequency = g_mbm_header.drum_frequencies_music[drum_set - 1][i - FIRST_DRUM_CHANNEL];

    write_music_frequency(i, frequency & 0xFF, frequency >> 8);
  }
}

static uint8_t calculate_note(const uint8_t channel)
{
  uint8_t note = g_step_buffer[channel] + g_transpose_value;
  if(note > NOTE_ON + DEFAULT_TRANSPOSE)
      note -= NOTE_ON;
  else if(note < DEFAULT_TRANSPOSE + 1)
      note += NOTE_ON;

  return note - DEFAULT_TRANSPOSE;
}

void play_event(const uint8_t channel, MBM_NOTE_DATA *note_data)
{
  uint8_t note = calculate_note(channel);

  note_data->last_note = note;

  uint16_t frequency = g_frequency_table[note - 1] << 1;

  /* mmple: reverb is added twice to the low byte only, then the 16 bit value is decremented */
  frequency = (frequency & 0xFF00) | (uint8_t)((frequency & 0xFF) + (g_mbm_status_table[channel].reverb_value << 1));
  frequency--;

  note_data->next_frequency_low  = frequency & 0xFF;
  note_data->next_frequency_high = frequency >> 8;
}

void play_event_music(const uint8_t channel, MBM_NOTE_DATA *note_data)
{
  uint8_t note = calculate_note(channel);

  note_data->last_note = note;

  /* The frequency table is in OPLL format: use it as is, reverb is added once to the low byte */
  uint16_t frequency = g_frequency_table[note - 1];

  note_data->next_frequency_low  = (frequency & 0xFF) + g_mbm_status_table[channel].reverb_value;
  note_data->next_frequency_high = frequency >> 8;
}

void music_play_drum(void)
{
  uint8_t data = g_step_buffer[DRUM_CHANNEL] & 0x0F;

  /* Only when the drum channel is set to MSX-MUSIC */
  if(data && (g_stereo_settings[SAMPLE_CHANNEL] & CHANNEL_MUSIC))
  {
    uint8_t value = g_mbm_header.drum_setup_music_psg[data - 1];

    if(value >= 0x20)
    {
      /* Play PSG drum */
      uint8_t index = (((value << 3) | (value >> (8 - 3))) & 0x07) - 1;

      g_psg_count = g_psg_drums[index].psg_count;

      for(uint8_t i = 0; i < g_psg_drums[index].data_size; i++)
      {
          g_player_interface->write_psg_register(g_psg_drums[index].data[i][0], g_psg_drums[index].data[i][1]);
      }

      g_psg_volume = g_psg_drums[index].psg_volume;
      g_player_interface->write_psg_register(0x08, g_psg_volume);
    }
    if(g_mbm_header.sustain & 0x20)
    {
      /* Play FM drum */
      value &= 0x1F;
      g_player_interface->write_opll_fm_register(OPLL_REG_RHYTHM_MODE, value);
      g_player_interface->write_opll_fm_register(OPLL_REG_RHYTHM_MODE, value | OPLL_RHYTHM_ENABLE);
    }
  }
}

void note_on_event(const uint8_t channel)
{
  if(is_audio_channel_active(channel))
  {
    uint8_t reg  = g_audio_register_data[channel].frequency_register;
    uint8_t data = g_mbm_status_table[channel].audio.next_frequency_low;

    g_player_interface->write_opl_fm_register(reg, data);
    g_mbm_status_table[channel].audio.last_frequency_low = data;

    reg += 0x10;
    data = g_mbm_status_table[channel].audio.next_frequency_high & 0xDF;
    g_player_interface->write_opl_fm_register(reg, data);
    
    data = g_mbm_status_table[channel].audio.next_frequency_high | 0x20;
    g_player_interface->write_opl_fm_register(reg, data);
    g_mbm_status_table[channel].audio.last_frequency_high = data;
  }

  if(is_music_channel_active(channel))
  {
    MBM_NOTE_DATA *music = &g_mbm_status_table[channel].music;

    g_player_interface->write_opll_fm_register(OPLL_REG_FNUM_LOW(channel), music->next_frequency_low);
    music->last_frequency_low = music->next_frequency_low;

    /* Write the frequency with key off first, then with key on */
    g_player_interface->write_opll_fm_register(OPLL_REG_KEYON_BLOCK(channel), music->next_frequency_high);

    music->last_frequency_high = music->next_frequency_high | OPLL_KEYON_BIT;
    g_player_interface->write_opll_fm_register(OPLL_REG_KEYON_BLOCK(channel), music->last_frequency_high);
  }
}

void note_off_event(const uint8_t channel)
{
  if(is_audio_channel_active(channel))
  {
    uint8_t reg = g_audio_register_data[channel].frequency_register;
    uint8_t data = g_mbm_status_table[channel].audio.last_frequency_low;

    g_player_interface->write_opl_fm_register(reg, data);

    reg += 0x10;
    data = g_mbm_status_table[channel].audio.last_frequency_high & 0xDF;

    g_player_interface->write_opl_fm_register(reg, data);
    g_mbm_status_table[channel].audio.last_frequency_high = data;
  }

  if(is_music_channel_active(channel))
  {
    MBM_NOTE_DATA *music = &g_mbm_status_table[channel].music;

    music->last_frequency_high &= ~OPLL_KEYON_BIT;
    write_music_frequency(channel, music->last_frequency_low, music->last_frequency_high);
  }
}

void instrument_change_event(const uint8_t channel)
{
  g_mbm_status_table[channel].frequency_mode = FREQUENCY_MODE_NORMAL;

  uint8_t instrument = g_step_buffer[channel] - INSTRUMENT_CHANGE + 1;

  if(is_audio_channel_active(channel))
  {
    update_instrument_audio(channel, instrument);
  }

  if(is_music_channel_active(channel))
  {
    update_instrument_music(channel, instrument);
  }
}

void volume_change_event(const uint8_t channel)
{
  if(is_audio_channel_active(channel))
  {
    /* chmodv: the value 0 - 62 is the total level, written as is */
    g_player_interface->write_opl_fm_register(g_audio_register_data[channel].volume_register, g_step_buffer[channel] - VOLUME_CHANGE);
  }   

  if(is_music_channel_active(channel))
  {
    /* Volume 0 - 62 becomes 0 - 15; the custom instrument is instrument 0 */
    uint8_t instrument = g_mbm_status_table[channel].music.last_instrument;
    if(instrument >= FIRST_CUSTOM_INSTRUMENT) instrument = 0;

    g_player_interface->write_opll_fm_register(OPLL_REG_INST_VOLUME(channel), (instrument << 4) | ((g_step_buffer[channel] - VOLUME_CHANGE) >> 2));
  }
}

void stereo_change_event(const uint8_t channel)
{
  g_mbm_status_table[channel].frequency_mode = FREQUENCY_MODE_NORMAL;

  g_stereo_settings[channel] = g_step_buffer[channel] - STEREO_SET + 1;

  if(!is_audio_channel_active(channel))
  {
    uint8_t reg = g_audio_register_data[channel].frequency_register;
    g_player_interface->write_opl_fm_register(reg, 0x00);
    reg += 0x10;
    g_player_interface->write_opl_fm_register(reg, 0x00);
  }

  if(!is_music_channel_active(channel))
  {
    /* In rhythm mode channels 7 - 9 hold the drum frequencies, so leave those alone */
    if(!(g_mbm_header.sustain & 0x20) || channel < FIRST_DRUM_CHANNEL)
      write_music_frequency(channel, 0x00, 0x00);
  }
}

void note_link_event(const uint8_t channel)
{
  int8_t link = g_step_buffer[channel] - 189;
  g_mbm_status_table[channel].frequency_mode = FREQUENCY_MODE_NORMAL;

  if(is_audio_channel_active(channel))
  {
    g_mbm_status_table[channel].audio.last_note += link;

    uint8_t reg = g_audio_register_data[channel].frequency_register;
    uint16_t frequency = (2 * g_frequency_table[g_mbm_status_table[channel].audio.last_note - 1]) - 1;

    uint8_t data = frequency & 0xFF;
    data += g_mbm_status_table[channel].reverb_value;
    data += g_mbm_status_table[channel].reverb_value;

    g_player_interface->write_opl_fm_register(reg, data);
    g_mbm_status_table[channel].audio.last_frequency_low = data;

    data = frequency >> 8;
    data |= 0x20;

    reg += 0x10;
    g_player_interface->write_opl_fm_register(reg, data);
    g_mbm_status_table[channel].audio.last_frequency_high = data;
  }

  if(is_music_channel_active(channel))
  {
    MBM_NOTE_DATA *music = &g_mbm_status_table[channel].music;

    music->last_note += link;

    uint16_t frequency = g_frequency_table[music->last_note - 1];

    music->last_frequency_low  = (frequency & 0xFF) + g_mbm_status_table[channel].reverb_value;
    music->last_frequency_high = (frequency >> 8) | OPLL_KEYON_BIT;

    write_music_frequency(channel, music->last_frequency_low, music->last_frequency_high);
  }
}

void pitch_event(const uint8_t channel)
{
  int8_t value = g_step_buffer[channel] - 208;
  g_mbm_status_table[channel].frequency_mode = FREQUENCY_MODE_PITCH_BEND;
  g_mbm_status_table[channel].pitch_bend_value = value;

  /* chpidm: prepare the MSX-AUDIO frequency for bending down (double F-number, one block lower) */
  if(value < 0 && is_audio_channel_active(channel))
  {
    MBM_NOTE_DATA *audio = &g_mbm_status_table[channel].audio;
    uint8_t high = audio->last_frequency_high;

    if(!(high & 0x02))
    {
      uint16_t fnum = (((uint16_t)(high & 0xDF) << 8) | audio->last_frequency_low) << 1;

      audio->last_frequency_low  = fnum & 0xFF;
      audio->last_frequency_high = ((high & 0xFC) - 4) | ((fnum >> 8) & 0x03);
    }
  }

  /* chpidp: prepare the MSX-MUSIC frequency for bending down */
  if(value < 0 && is_music_channel_active(channel))
  {
    MBM_NOTE_DATA *music = &g_mbm_status_table[channel].music;

    if(!(music->last_frequency_high & 0x01))
    {
      music->last_frequency_high--;
      music->last_frequency_low <<= 1;
    }
  }
}

static void change_brightness(const uint8_t channel, const uint8_t delta)
{
  if(is_audio_channel_active(channel))
  {
    uint8_t value = delta + g_mbm_status_table[channel].audio.brightness;

    g_mbm_status_table[channel].audio.brightness = value;

    g_player_interface->write_opl_fm_register(g_audio_register_data[channel].volume_register - 3, value);
  }

  /* Only the custom instrument has a brightness; its register is shared by all channels */
  if(is_music_channel_active(channel) && g_mbm_status_table[channel].music.last_instrument >= FIRST_CUSTOM_INSTRUMENT)
  {
    uint8_t value = delta + g_mbm_status_table[channel].music.brightness;

    g_mbm_status_table[channel].music.brightness = value;

    g_player_interface->write_opll_fm_register(OPLL_REG_CUSTOM_MOD_KSLTL, value);
  }
}

void brightness_negative_event(const uint8_t channel)
{
  change_brightness(channel, g_step_buffer[channel] - 224);
}

void reverb_change_event(const uint8_t channel)
{
  g_mbm_status_table[channel].reverb_value = g_step_buffer[channel] - 227;
}

void brightness_positive_event(const uint8_t channel)
{
  change_brightness(channel, g_step_buffer[channel] - 230);
}

void sustain_event(const uint8_t channel)
{
  g_mbm_status_table[channel].frequency_mode = FREQUENCY_MODE_NORMAL;

  if(is_audio_channel_active(channel))
  {
    uint8_t reg  = g_audio_register_data[channel].frequency_register;
    uint8_t data = g_mbm_status_table[channel].audio.last_frequency_low;

    g_player_interface->write_opl_fm_register(reg, data);

    reg += 0x10;
    data = g_mbm_status_table[channel].audio.last_frequency_high & 0xDF;

    g_player_interface->write_opl_fm_register(reg, data);
    g_mbm_status_table[channel].audio.last_frequency_high = data;
  }

  if(is_music_channel_active(channel))
  {
    MBM_NOTE_DATA *music = &g_mbm_status_table[channel].music;

    /* Key off with sustain on */
    music->last_frequency_high = (music->last_frequency_high & ~OPLL_KEYON_BIT) | OPLL_SUSTAIN_BIT;
    write_music_frequency(channel, music->last_frequency_low, music->last_frequency_high);
  }
}

void modulation_event(const uint8_t channel)
{
  g_mbm_status_table[channel].frequency_mode = FREQUENCY_MODE_MODULATION;
}

void play_sample(uint8_t frequency, uint8_t volume, uint8_t sample_number)
{
  /* Frequency 0 = keep the previous delta-N (1 - 60 select g_sample_delta_n) */
  if(frequency)
  {
    frequency--;

    if(frequency < sizeof(g_sample_delta_n) / sizeof(g_sample_delta_n[0]))
    {
      g_player_interface->write_adpcm_register(0x11, g_sample_delta_n[frequency].delta_n_high);
      g_player_interface->write_adpcm_register(0x10, g_sample_delta_n[frequency].delta_n_low);
    }
  }

  if(volume)
    g_player_interface->write_adpcm_register(0x12, (uint8_t)((volume << 1) | 1));

  /* Sample 0 = no new sample, 1 - 14 select a block from the sample kit header */
  if(!sample_number) return;

  sample_number--;
  if(sample_number >= NR_OF_SAMPLE_BLOCKS) return;

  g_player_interface->write_adpcm_register(0x09, g_sample_blocks[sample_number].start_address_low);
  g_player_interface->write_adpcm_register(0x0a, g_sample_blocks[sample_number].start_address_high);

  g_player_interface->write_adpcm_register(0x0b, g_sample_blocks[sample_number].end_address_low);
  g_player_interface->write_adpcm_register(0x0c, g_sample_blocks[sample_number].end_address_high);

  g_player_interface->write_adpcm_register(OPL_ADPCM_CONTROL, OPL_ADPCM_RESET_BIT);
  g_player_interface->write_adpcm_register(OPL_ADPCM_CONTROL, OPL_ADPCM_START_BIT | 0x20);
}

bool load_sample_kit(const char* file_name)
{
  bool result = false;

  char* sample_kit_name = (char *)READ_BUFFER;

  strcpy(sample_kit_name, file_name);
  uint8_t found = strlen(sample_kit_name) - 1;
  while(sample_kit_name[found] != '\\' && sample_kit_name[found] != ':' && found > 0) found--;
  if(found) 
    sample_kit_name[found + 1] = '\0';
  else
    sample_kit_name[found] = '\0';

  uint8_t l = strlen(sample_kit_name);
  uint8_t c = 0;

  while(c < 8 && g_mbm_header.sample_kit_name[c] != ' ')
  {
    sample_kit_name[l + c] = g_mbm_header.sample_kit_name[c];
    c++;
  }
  sample_kit_name[l + c] = '\0';

  strcat(sample_kit_name, ".MBK");

  if(!g_player_interface->file_exists(sample_kit_name))
  {
    /* Try to load the sample kit based on the file name */
    strcpy(sample_kit_name, file_name);
    sample_kit_name[strlen(sample_kit_name) - 4] = '\0';
    strcat(sample_kit_name, ".MBK");
  }

  if(g_player_interface->file_exists(sample_kit_name))
  {
    result = true;

    g_player_interface->file_open(sample_kit_name);

    // Reset ADPCM
    g_player_interface->write_adpcm_register(OPL_ADPCM_CONTROL, OPL_ADPCM_RESET_BIT);

    // Sample RAM type
    g_player_interface->write_adpcm_register(0x08, 0x00);

    // Set sample RAM address
    g_player_interface->write_adpcm_register(0x09, 0x00);
    g_player_interface->write_adpcm_register(0x0a, 0x00);
    g_player_interface->write_adpcm_register(0x0b, 0xff);
    g_player_interface->write_adpcm_register(0x0c, 0x1f);

    // Enable sample RAM write after setting the address; this latches the start address
    g_player_interface->write_adpcm_register(OPL_ADPCM_CONTROL, 0x60);

    /* The kit starts with a 56 byte block table (14 x start/end), which is not sample data */
    g_player_interface->file_read((uint8_t *)g_sample_blocks, SAMPLE_FILE_HEADER_SIZE);

    /* Followed by 32 KB of ADPCM data, loaded into sample RAM from address 0 */
    for(uint8_t i = 0; i < NR_OF_SAMPLE_BLOCK_CHUNKS; i++)
    {
      g_player_interface->file_read((uint8_t *)READ_BUFFER, READ_BUFFER_SIZE);
      g_player_interface->write_adpcm_data((uint8_t*)READ_BUFFER, READ_BUFFER_SIZE);
    }
    g_player_interface->file_close();

    /* Finish the RAM write: clear flags, reset ADPCM */
    g_player_interface->write_adpcm_register(0x04, 0x78);
    g_player_interface->write_adpcm_register(0x04, 0x80);
    g_player_interface->write_adpcm_register(OPL_ADPCM_CONTROL, OPL_ADPCM_RESET_BIT);
  }

  return result;
}