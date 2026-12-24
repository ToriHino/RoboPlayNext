/*
 * MOD: Amiga MOD player implementation for RoboPlay
 */

#include "player_interface.h"
#include "mod.h"

#define READ_BUFFER      WORKING_BUFFER
#define READ_BUFFER_SIZE WORKING_BUFFER_SIZE

#pragma save
#pragma disable_warning 110

/* =========================================================
 * RoboPlay player interface
 * ========================================================= */

/* =========================================================
 * Player interface: get_player_info
 *
 * Return a short string identifying this player implementation.
 * ========================================================= */
const char *get_player_info(void)
{
  return "Amiga Module player V1.3 by RoboSoft";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
const char *get_song_title(void)
{
  return g_mod_header.song_name;
}

/* =========================================================
 * Player interface: get_song_author
 *
 * Return the author of the currently loaded song.
 * ========================================================= */
const char *get_song_author(void)
{
  return "-";
}

/* =========================================================
 * Player interface: get_song_description
 *
 * Returns the description of the currently loaded song.
 * ========================================================= */
const char *get_song_description(void)
{
  return g_file_formats[g_module_type].description;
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
  float refresh = (float) g_bpm * 0.4;
  return refresh;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified MOD file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char *file_name)
{
  g_player_interface->use_audio_type(AUDIO_TYPE_OPL4_WAVE);

  /* Set OPL4 to memory access mode */
  OPL_WAVE_WRITE(0x02, 0x11);

  g_player_interface->file_open(file_name);
  g_player_interface->file_read(&g_mod_header, sizeof(MOD_HEADER));

  for (uint8_t i = 0; i < sizeof(g_file_formats) / sizeof(g_file_formats[0]); i++)
  {
    if (g_mod_header.module_type[0] == g_file_formats[i].id[0] &&
        g_mod_header.module_type[1] == g_file_formats[i].id[1] &&
        g_mod_header.module_type[2] == g_file_formats[i].id[2] &&
        g_mod_header.module_type[3] == g_file_formats[i].id[3])
    {
      g_module_type = i;
      break;
    }
  }

  uint8_t max_pattern = 0;
  for (uint8_t pattern = 0; pattern < 128; pattern++)
  {
    if (g_mod_header.pattern_table[pattern] > max_pattern)
      max_pattern = g_mod_header.pattern_table[pattern];
  }

  read_patterns(max_pattern + 1);

  /* Discover all (sample, offset) pairs used by effect 9xx before
   * writing wave headers, so extra headers can be allocated. */
  g_nr_offset_headers = 0;
  scan_offset_effects();

  read_samples();
  create_offset_headers();

  g_player_interface->file_close();

  /* Set OPL4 to sound generation mode */
  OPL_WAVE_WRITE(0x02, 0x10);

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

  for (uint8_t channel = 0; channel < g_file_formats[g_module_type].nr_of_channels; channel++)
  {
    g_channel_info[channel].sample_number          = 0;
    g_channel_info[channel].old_sample_number      = 0;
    g_channel_info[channel].wave_number            = 0;
    g_channel_info[channel].note_number            = 0;
    g_channel_info[channel].period                 = 0;
    g_channel_info[channel].volume                 = 0;
    g_channel_info[channel].temp_command           = 0;
    g_channel_info[channel].pitch_bend_speed       = 0;
    g_channel_info[channel].vibrato_command        = 0;
    g_channel_info[channel].vibrato_table_position = 0;
    g_channel_info[channel].tremolo_command        = 0;
    g_channel_info[channel].tremolo_table_position = 0;
    g_channel_info[channel].wave_control           = 0;
    g_channel_info[channel].pattern_loop_start     = 0;
    g_channel_info[channel].pattern_loop_count     = 0;
    g_channel_info[channel].sample_offset          = 0;
  }

  g_bpm        = 125;
  g_speed      = 6;
  g_speed_step = 1;

  g_song_position = 255;
  g_pattern_step  = MAX_PATTERN_STEP;

  g_arpeggio   = 0;
  g_command_E5 = 0;
  g_command_EE = 0;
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
  g_speed_step--;

  if (!g_speed_step)
  {
    g_speed_step = g_speed;

    if (g_command_EE)
    {
      g_command_EE--;
      return true;
    }

    next_pattern_step();

    for (uint8_t channel = 0; channel < g_file_formats[g_module_type].nr_of_channels; channel++)
    {
      g_command_E5 = 0;
      set_sample(channel);
      handle_command(channel);

      if (!((g_step_data[channel].effect_command == 0x0E) &&
            (g_step_data[channel].extended_command == 0x0D) && g_step_data[channel].effect_data))
      {
        new_note(channel);

        if (g_step_data[channel].effect_command == 0x0E)
        {
          switch (g_step_data[channel].extended_command)
          {
          case 0x09:
            /* Key on follows below, which restarts the sample */
            if (g_step_data[channel].effect_data && !g_step_data[channel].period &&
                g_channel_info[channel].wave_number)
              set_key_on(channel, false);
            break;
          case 0x01:
            g_channel_info[channel].period -= g_step_data[channel].effect_data;
            if (g_channel_info[channel].period < 108) g_channel_info[channel].period = 108;
            set_frequency(channel, g_channel_info[channel].period);
            break;
          case 0x02:
            g_channel_info[channel].period += g_step_data[channel].effect_data;
            if (g_channel_info[channel].period > 907) g_channel_info[channel].period = 907;
            set_frequency(channel, g_channel_info[channel].period);
            break;
          }
        }
      }

      set_total_level(channel, g_channel_info[channel].volume);
      set_key_on(channel, true);
    }
  }
  else
  {
    g_arpeggio = (g_arpeggio < 2) ? g_arpeggio + 1 : 0;

    for (uint8_t channel = 0; channel < g_file_formats[g_module_type].nr_of_channels; channel++)
    {
      handle_off_note_command(channel);
    }
  }

  return true;
}

/* =========================================================
 * Support functions
 * ========================================================= */

void read_patterns(uint8_t nr_of_patterns)
{
  uint16_t offset          = 0;
  uint8_t  current_segment = g_player_interface->memory_get_initial_segment();

  g_pattern_size =
      g_file_formats[g_module_type].nr_of_channels * STEP_DATA_SIZE * (MAX_PATTERN_STEP + 1);

  for (uint8_t i = 0; i < nr_of_patterns; i++)
  {
    /* A pattern is addressed as segment + address, so it must never straddle two segments */
    if (SONG_DATA_SIZE - offset < g_pattern_size)
    {
      current_segment = g_player_interface->memory_allocate_segment();
      g_player_interface->memory_activate_segment(current_segment);
      offset = 0;
    }

    g_pattern_info[i].segment = current_segment;
    g_pattern_info[i].address = SONG_BASE + offset;

    g_player_interface->file_read_to_segment(offset, g_pattern_size);
    offset += g_pattern_size;
  }
}

void write_opl_wave_header(uint16_t header_address, uint32_t start, uint16_t loop, uint16_t end)
{
  OPL_WAVE_WRITE(3, 0x20);
  OPL_WAVE_WRITE(4, (header_address >> 8) & 0xFF);
  OPL_WAVE_WRITE(5, header_address & 0xFF);

  /* Start address (24-bit) */
  OPL_WAVE_WRITE(6, (start >> 16) & 0x3F);
  OPL_WAVE_WRITE(6, (start >> 8) & 0xFF);
  OPL_WAVE_WRITE(6, start & 0xFF);

  /* Loop address (16-bit, relative to start) */
  OPL_WAVE_WRITE(6, (loop >> 8) & 0xFF);
  OPL_WAVE_WRITE(6, loop & 0xFF);

  /* End address (16-bit, complemented relative form) */
  OPL_WAVE_WRITE(6, (end >> 8) & 0xFF);
  OPL_WAVE_WRITE(6, end & 0xFF);

  OPL_WAVE_WRITE(6, 0);    /* LFO, VIB                */
  OPL_WAVE_WRITE(6, 0xF0); /* AR, D1R                 */
  OPL_WAVE_WRITE(6, 0xFF); /* DL, D2R                 */
  OPL_WAVE_WRITE(6, 0x0F); /* Rate correction , RR    */
  OPL_WAVE_WRITE(6, 0);    /* AM                      */
}

void read_samples(void)
{
  uint16_t bytes_left, bytes_read, read_size;

  uint32_t wave_address   = OPL_WAVE_MEMORY + 384 * 12;
  uint16_t header_address = 0;

  uint32_t start;
  uint16_t loop, end;

  for (uint8_t i = 0; i < NR_OF_SAMPLES; i++)
  {
    g_mod_header.sample_info[i].sample_length = ((g_mod_header.sample_info[i].sample_length << 8) |
                                                 (g_mod_header.sample_info[i].sample_length >> 8)) *
                                                2;
    g_mod_header.sample_info[i].sample_repeat_point =
        ((g_mod_header.sample_info[i].sample_repeat_point << 8) |
         (g_mod_header.sample_info[i].sample_repeat_point >> 8)) *
        2;
    g_mod_header.sample_info[i].sample_repeat_length =
        ((g_mod_header.sample_info[i].sample_repeat_length << 8) |
         (g_mod_header.sample_info[i].sample_repeat_length >> 8)) *
        2;

    start             = wave_address;
    g_sample_start[i] = start;

    loop = g_mod_header.sample_info[i].sample_length - 1;
    end  = (g_mod_header.sample_info[i].sample_length - 1) ^ 0xFFFF;

    if (g_mod_header.sample_info[i].sample_repeat_point > 0 ||
        g_mod_header.sample_info[i].sample_repeat_length > 4)
    {
      loop = g_mod_header.sample_info[i].sample_repeat_point;
      end  = (loop + g_mod_header.sample_info[i].sample_repeat_length - 1) ^ 0xFFFF;
    }

    write_opl_wave_header(header_address, start, loop, end);
    header_address += 12;

    /* Set wave memory address for sample data */
    OPL_WAVE_WRITE(3, (wave_address >> 16) & 0x3F);
    OPL_WAVE_WRITE(4, (wave_address >> 8) & 0xFF);
    OPL_WAVE_WRITE(5, wave_address & 0xFF);

    bytes_left = g_mod_header.sample_info[i].sample_length;
    while (bytes_left)
    {
      read_size  = (bytes_left > READ_BUFFER_SIZE) ? READ_BUFFER_SIZE : bytes_left;
      bytes_read = g_player_interface->file_read((void *) READ_BUFFER, read_size);

      g_player_interface->write_opl_wave_data((uint8_t *) READ_BUFFER, bytes_read);

      wave_address += bytes_read;
      bytes_left -= bytes_read;
    }
  }
}

/* Walk the song in playing order and collect unique (sample, offset) pairs.
 * Tracks the last sample number and last 9xx value per channel, so that
 * a note without instrument and a 900 resolve the same way as in playback. */
void scan_offset_effects(void)
{
  uint8_t last_sample[MAX_NR_OF_CHANNELS];
  uint8_t last_offset[MAX_NR_OF_CHANNELS];
  uint8_t nr_channels = g_file_formats[g_module_type].nr_of_channels;

  for (uint8_t ch = 0; ch < MAX_NR_OF_CHANNELS; ch++)
  {
    last_sample[ch] = 0;
    last_offset[ch] = 0;
  }

  for (uint8_t position = 0; position < g_mod_header.song_length; position++)
  {
    uint8_t p = g_mod_header.pattern_table[position];

    g_player_interface->memory_activate_segment(g_pattern_info[p].segment);

    for (uint8_t step = 0; step <= MAX_PATTERN_STEP; step++)
    {
      uint8_t *current_step = g_pattern_info[p].address + (step * (nr_channels * STEP_DATA_SIZE));

      for (uint8_t channel = 0; channel < nr_channels; channel++)
      {
        uint8_t sample_number  = (current_step[0] & 0xF0) + ((current_step[2] >> 4) & 0x0F);
        uint8_t effect_command = current_step[2] & 0x0F;
        uint8_t effect_data    = current_step[3];
        bool    has_note       = (current_step[0] & 0x0F) || current_step[1];

        if (sample_number) last_sample[channel] = sample_number;

        if (effect_command == 0x09 && effect_data) last_offset[channel] = effect_data;

        if (effect_command == 0x09 && has_note && last_offset[channel])
        {
          uint8_t smp = last_sample[channel];
          if (smp)
          {
            /* Already recorded? */
            bool found = false;
            for (uint8_t i = 0; i < g_nr_offset_headers; i++)
            {
              if (g_offset_headers[i].sample_number == smp &&
                  g_offset_headers[i].offset == last_offset[channel])
              {
                found = true;
                break;
              }
            }
            if (!found && g_nr_offset_headers < MAX_OFFSET_HEADERS)
            {
              g_offset_headers[g_nr_offset_headers].sample_number = smp;
              g_offset_headers[g_nr_offset_headers].offset        = last_offset[channel];
              g_offset_headers[g_nr_offset_headers].wave_number =
                  FIRST_OFFSET_WAVE + g_nr_offset_headers;
              g_nr_offset_headers++;
            }
          }
        }

        current_step += STEP_DATA_SIZE;
      }
    }
  }
}

/* Create additional OPL wave headers that start at sample_start + offset*256.
 * An offset at or past the end behaves like ProTracker: a looped sample
 * goes straight to its loop, a one-shot sample stays silent. */
void create_offset_headers(void)
{
  for (uint8_t i = 0; i < g_nr_offset_headers; i++)
  {
    uint8_t  smp_idx     = g_offset_headers[i].sample_number - 1;
    uint16_t byte_offset = (uint16_t) g_offset_headers[i].offset * 256;
    uint16_t sample_len  = g_mod_header.sample_info[smp_idx].sample_length;
    uint16_t rep_point   = g_mod_header.sample_info[smp_idx].sample_repeat_point;
    uint16_t rep_len     = g_mod_header.sample_info[smp_idx].sample_repeat_length;
    bool     has_loop    = (rep_point > 0 || rep_len > 4);
    uint16_t loop_end    = rep_point + rep_len; /* first byte after loop region */

    uint32_t start = g_sample_start[smp_idx];
    uint16_t loop, length;

    /* Empty sample: nothing to offset into */
    if (sample_len == 0)
    {
      g_offset_headers[i].wave_number = g_offset_headers[i].sample_number;
      continue;
    }

    if (has_loop && byte_offset < loop_end && byte_offset < sample_len)
    {
      /* Before or inside the loop */
      start += byte_offset;
      loop   = (rep_point > byte_offset) ? rep_point - byte_offset : 0;
      length = loop_end - byte_offset;
    }
    else if (has_loop && (rep_point > 0 || byte_offset >= sample_len))
    {
      /* Past the loop: play the loop itself */
      start += rep_point;
      loop   = 0;
      length = rep_len;
    }
    else if (byte_offset < sample_len)
    {
      /* Play the remaining data once */
      start += byte_offset;
      length = sample_len - byte_offset;
      loop   = length - 1;
    }
    else
    {
      /* One-shot sample, offset past the end: loop the first word,
       * which is silence in a normal MOD sample */
      loop   = 0;
      length = 2;
    }

    /* Header index for wave number N is (N-1)*12.
     * Base samples occupy 0..30; offset waves start at FIRST_OFFSET_WAVE. */
    uint16_t header_address = (g_offset_headers[i].wave_number - 1) * 12;
    write_opl_wave_header(header_address, start, loop, (length - 1) ^ 0xFFFF);
  }
}

uint8_t find_offset_wave(uint8_t sample_number, uint8_t offset)
{
  if (offset == 0) return sample_number;

  for (uint8_t i = 0; i < g_nr_offset_headers; i++)
  {
    if (g_offset_headers[i].sample_number == sample_number && g_offset_headers[i].offset == offset)
      return g_offset_headers[i].wave_number;
  }

  /* No matching header (offset past end of sample, or table full) –
   * fall back to the base sample. */
  return sample_number;
}

void next_pattern_step(void)
{
  g_pattern_step++;

  if (g_pattern_step > MAX_PATTERN_STEP)
  {
    g_song_position = (g_song_position < (g_mod_header.song_length - 1)) ? g_song_position + 1 : 0;
    g_pattern_step  = 0;

    set_pattern_segment();
  }

  update_step_data();
}

void set_pattern_segment(void)
{
  g_player_interface->memory_activate_segment(
      g_pattern_info[g_mod_header.pattern_table[g_song_position]].segment);
}

void update_step_data(void)
{
  uint8_t *current_step =
      g_pattern_info[g_mod_header.pattern_table[g_song_position]].address +
      (g_pattern_step * (g_file_formats[g_module_type].nr_of_channels * STEP_DATA_SIZE));
  for (uint8_t channel = 0; channel < g_file_formats[g_module_type].nr_of_channels; channel++)
  {
    g_step_data[channel].sample_number = (current_step[0] & 0xF0) + ((current_step[2] >> 4) & 0x0F);
    g_step_data[channel].period        = ((current_step[0] & 0x0F) << 8) + current_step[1];
    g_step_data[channel].effect_command = current_step[2] & 0x0F;
    g_step_data[channel].effect_data    = current_step[3];
    if (g_step_data[channel].effect_command == 0x0E)
    {
      g_step_data[channel].extended_command = g_step_data[channel].effect_data >> 4;
      g_step_data[channel].effect_data &= 0x0F;
    }
    current_step += STEP_DATA_SIZE;
  }
}

static void handle_extended_command(uint8_t channel)
{
  switch (g_step_data[channel].extended_command)
  {
  case 0x04:
    g_channel_info[channel].wave_control &= 0xFC;
    g_channel_info[channel].wave_control |= g_step_data[channel].effect_data;
    g_channel_info[channel].vibrato_table_position = 0;
    break;
  case 0x05:
    g_command_E5 = g_step_data[channel].effect_data;
    break;
  case 0x07:
    g_channel_info[channel].wave_control &= 0xF3;
    g_channel_info[channel].wave_control |= (g_step_data[channel].effect_data << 2);
    g_channel_info[channel].tremolo_table_position = 0;
    break;
  case 0x0A:
    g_channel_info[channel].volume += g_step_data[channel].effect_data;
    if (g_channel_info[channel].volume > MAX_VOLUME) g_channel_info[channel].volume = MAX_VOLUME;
    set_total_level(channel, g_channel_info[channel].volume);
    break;
  case 0x0B:
    if (g_channel_info[channel].volume >= g_step_data[channel].effect_data)
      g_channel_info[channel].volume -= g_step_data[channel].effect_data;
    else
      g_channel_info[channel].volume = 0;
    set_total_level(channel, g_channel_info[channel].volume);
    break;
  case 0x0C:
    if (!g_step_data[channel].effect_data)
    {
      g_channel_info[channel].volume = 0;
      set_total_level(channel, g_channel_info[channel].volume);
    }
    break;
  case 0x0E:
    g_command_EE = g_step_data[channel].effect_data;
    break;
  case 0x0F:
    break;
  }
}

void handle_command(uint8_t channel)
{
  switch (g_step_data[channel].effect_command)
  {
  case 0x00:
    g_arpeggio = 0;
    set_frequency(channel, g_channel_info[channel].period);
    break;
  case 0x09:
    /* Sample offset – applied when the note is started in new_note().
     * The effect data is already available via g_step_data; nothing
     * else is required on the command tick itself. */
    break;
  case 0x04:
    g_channel_info[channel].temp_command = g_channel_info[channel].period;

    if (g_step_data[channel].effect_data & 0xF0)
    {
      g_channel_info[channel].vibrato_command &= 0x0F;
      g_channel_info[channel].vibrato_command |= (g_step_data[channel].effect_data & 0xF0);
    }
    if (g_step_data[channel].effect_data & 0x0F)
    {
      g_channel_info[channel].vibrato_command &= 0xF0;
      g_channel_info[channel].vibrato_command |= (g_step_data[channel].effect_data & 0x0F);
    }
    break;
  case 0x07:
    if (g_step_data[channel].effect_data & 0xF0)
    {
      g_channel_info[channel].tremolo_command &= 0x0F;
      g_channel_info[channel].tremolo_command |= (g_step_data[channel].effect_data & 0xF0);
    }
    if (g_step_data[channel].effect_data & 0x0F)
    {
      g_channel_info[channel].tremolo_command &= 0xF0;
      g_channel_info[channel].tremolo_command |= (g_step_data[channel].effect_data & 0x0F);
    }
    break;
  case 0x0C:
    g_channel_info[channel].volume =
        (g_step_data[channel].effect_data > 64) ? 64 : g_step_data[channel].effect_data;
    set_total_level(channel, g_channel_info[channel].volume);
    break;
  case 0x0E:
    handle_extended_command(channel);
    break;
  case 0x0F:
    if (g_step_data[channel].effect_data < 32)
    {
      g_speed      = g_step_data[channel].effect_data;
      g_speed_step = g_speed;
    }
    else
    {
      g_bpm = g_step_data[channel].effect_data;
      g_player_interface->update_refresh_rate();
    }
    break;
  }
}

void handle_extended_off_note_command(uint8_t channel)
{
  switch (g_step_data[channel].extended_command)
  {
  case 0x06:
    if (g_speed_step == 1)
    {
      if (!g_step_data[channel].effect_data)
      {
        g_channel_info[channel].pattern_loop_start = g_pattern_step - 1;
      }
      else
      {
        if (g_channel_info[channel].pattern_loop_count < g_step_data[channel].effect_data)
        {
          g_channel_info[channel].pattern_loop_count++;
          g_pattern_step = g_channel_info[channel].pattern_loop_start;
        }
        else
          g_channel_info[channel].pattern_loop_count = 0;
      }
    }
    break;
  case 0x09:
    /* Retrigger every x ticks */
    if (g_step_data[channel].effect_data && g_channel_info[channel].wave_number &&
        !((uint8_t) (g_speed - g_speed_step) % g_step_data[channel].effect_data))
    {
      set_key_on(channel, false);
      set_total_level(channel, g_channel_info[channel].volume);
      set_key_on(channel, true);
    }
    break;
  case 0x0C:
    /* Note cut on tick x */
    if ((uint8_t) (g_speed - g_speed_step) == g_step_data[channel].effect_data)
    {
      g_channel_info[channel].volume = 0;
      set_total_level(channel, g_channel_info[channel].volume);
    }
    break;
  case 0x0D:
    /* Note delay: start the note on tick x */
    if ((uint8_t) (g_speed - g_speed_step) == g_step_data[channel].effect_data &&
        g_step_data[channel].period && g_channel_info[channel].sample_number)
    {
      g_command_E5 = 0;
      new_note(channel); /* keys off and selects the wave */
      set_total_level(channel, g_channel_info[channel].volume);
      set_key_on(channel, true);
    }
    break;
  }
}

void handle_off_note_command(uint8_t channel)
{
  switch (g_step_data[channel].effect_command)
  {
  case 0x00:
    if (g_step_data[channel].effect_data)
    {
      uint8_t note_number, new_note_number;

      if (!g_arpeggio)
      {
        set_frequency(channel, g_channel_info[channel].period);
      }
      else
      {
        note_number = g_channel_info[channel].note_number;

        if (g_arpeggio == 1)
          new_note_number = note_number + (g_step_data[channel].effect_data >> 4);
        else
          new_note_number = note_number + (g_step_data[channel].effect_data & 0x0F);

        set_frequency(channel, tune_period(channel, g_periods[new_note_number]));
        g_channel_info[channel].note_number = note_number;
      }
    }
    break;
  case 0x01:
    g_channel_info[channel].period -= g_step_data[channel].effect_data;
    if (g_channel_info[channel].period < 108) g_channel_info[channel].period = 108;
    set_frequency(channel, g_channel_info[channel].period);
    break;
  case 0x02:
    g_channel_info[channel].period += g_step_data[channel].effect_data;
    if (g_channel_info[channel].period > 907) g_channel_info[channel].period = 907;
    set_frequency(channel, g_channel_info[channel].period);
    break;
  case 0x03:
    tone_portamento(channel);
    break;
  case 0x04:
    vibrato(channel);
    break;
  case 0x05:
    tone_portamento(channel);
    volume_slide(channel);
    break;
  case 0x06:
    vibrato(channel);
    volume_slide(channel);
    break;
  case 0x07:
    tremolo(channel);
    break;
  case 0x0A:
    volume_slide(channel);
    break;
  case 0x0B:
    if (g_speed_step == 1)
    {
      g_song_position = g_step_data[channel].effect_data - 1;
      g_pattern_step  = MAX_PATTERN_STEP;
    }
    break;
  case 0x0D:
    if (g_speed_step == 1)
    {
      /* The parameter is written in decimal digits: D10 is row 10 */
      uint8_t row =
          (g_step_data[channel].effect_data >> 4) * 10 + (g_step_data[channel].effect_data & 0x0F);
      if (row > MAX_PATTERN_STEP) row = 0;

      if (++g_song_position >= g_mod_header.song_length) g_song_position = 0;
      g_pattern_step = row - 1; /* row 0 wraps to 255, next step makes it 0 */
      set_pattern_segment();
    }
    break;
  case 0x0E:
    handle_extended_off_note_command(channel);
    break;
  }
}

void set_sample(uint8_t channel)
{
  if (g_step_data[channel].sample_number)
  {
    g_channel_info[channel].sample_number = g_step_data[channel].sample_number;
    g_channel_info[channel].volume =
        g_mod_header.sample_info[g_step_data[channel].sample_number - 1].volume;
    g_channel_info[channel].vibrato_table_position = 0;
  }
}

void new_note(uint8_t channel)
{
  /* Remember the offset even when this row does not start a note */
  if (g_step_data[channel].effect_command == 0x09 && g_step_data[channel].effect_data)
    g_channel_info[channel].sample_offset = g_step_data[channel].effect_data;

  if (g_channel_info[channel].sample_number)
  {
    if (g_step_data[channel].effect_command == 0x03 || g_step_data[channel].effect_command == 0x05)
    {
      if (g_step_data[channel].effect_command == 0x03 && g_step_data[channel].effect_data)
        g_channel_info[channel].pitch_bend_speed = g_step_data[channel].effect_data;

      if (g_step_data[channel].period)
        g_channel_info[channel].temp_command = tune_period(channel, g_step_data[channel].period);
    }
    else if (g_step_data[channel].period)
    {
      set_total_level(channel, 0);
      set_key_on(channel, false);

      g_channel_info[channel].period = tune_period(channel, g_step_data[channel].period);
      set_frequency(channel, g_channel_info[channel].period);

      /* Resolve sample offset (effect 9xx). 900 reuses the previous value. */
      uint8_t offset =
          (g_step_data[channel].effect_command == 0x09) ? g_channel_info[channel].sample_offset : 0;
      uint8_t wave = find_offset_wave(g_channel_info[channel].sample_number, offset);

      /* Always (re)select the wave when the note starts so that an
       * offset header is used even if the base sample number is unchanged. */
      if (g_channel_info[channel].sample_number != g_channel_info[channel].old_sample_number ||
          wave != g_channel_info[channel].wave_number)
      {
        g_channel_info[channel].old_sample_number = g_channel_info[channel].sample_number;
        g_channel_info[channel].wave_number       = wave;
        set_sample_number(channel, wave);
      }
    }
  }
}

uint16_t tune_period(uint8_t channel, uint16_t period)
{
  uint8_t i;
  for (i = 0; i < NOTE_NUMBERS; i++)
  {
    if (g_periods[i] == period) break;
  }
  g_channel_info[channel].note_number = i;

  if (g_command_E5)
  {
    period += g_finetune_table[g_command_E5 - 1][g_channel_info[channel].note_number];
  }
  else if ((g_mod_header.sample_info[g_channel_info[channel].sample_number - 1].finetune & 0x0F))
  {
    uint8_t finetune =
        (g_mod_header.sample_info[g_channel_info[channel].sample_number - 1].finetune & 0x0F);
    period += g_finetune_table[finetune - 1][g_channel_info[channel].note_number];
  }

  return period;
}

void tone_portamento(uint8_t channel)
{
  if (g_channel_info[channel].period > g_channel_info[channel].temp_command)
  {
    if (g_channel_info[channel].period >= g_channel_info[channel].pitch_bend_speed)
      g_channel_info[channel].period -= g_channel_info[channel].pitch_bend_speed;
    else
      g_channel_info[channel].period = 0;

    if (g_channel_info[channel].period < g_channel_info[channel].temp_command)
      g_channel_info[channel].period = g_channel_info[channel].temp_command;
  }
  if (g_channel_info[channel].period < g_channel_info[channel].temp_command)
  {
    g_channel_info[channel].period += g_channel_info[channel].pitch_bend_speed;
    if (g_channel_info[channel].period > g_channel_info[channel].temp_command)
      g_channel_info[channel].period = g_channel_info[channel].temp_command;
  }

  set_frequency(channel, g_channel_info[channel].period);
}

void vibrato(uint8_t channel)
{
  uint8_t  vib_index;
  uint16_t vib_value;

  vib_index = (g_channel_info[channel].vibrato_table_position >> 2) & 0x1F;
  vib_value = g_vibrato_table[vib_index] * (g_channel_info[channel].vibrato_command & 0x0F);
  vib_value = vib_value >> 7;

  if (g_channel_info[channel].vibrato_table_position > 127)
    g_channel_info[channel].temp_command = g_channel_info[channel].period - vib_value;
  else
    g_channel_info[channel].temp_command = g_channel_info[channel].period + vib_value;

  g_channel_info[channel].vibrato_table_position +=
      ((g_channel_info[channel].vibrato_command >> 2) & 0x3C);

  set_frequency(channel, g_channel_info[channel].temp_command);
}

void tremolo(uint8_t channel)
{
  uint8_t  tremolo_index, volume;
  uint16_t tremolo_value;

  tremolo_index = (g_channel_info[channel].tremolo_table_position >> 2) & 0x1F;
  tremolo_value = g_vibrato_table[tremolo_index] * (g_channel_info[channel].tremolo_command & 0x0F);
  tremolo_value = tremolo_value >> 6;

  if (g_channel_info[channel].tremolo_table_position > 127)
  {
    volume = (g_channel_info[channel].volume >= tremolo_value)
                 ? g_channel_info[channel].volume - tremolo_value
                 : 0;
  }
  else
  {
    volume = g_channel_info[channel].volume + tremolo_value;
    if (volume > 64) volume = 64;
  }

  g_channel_info[channel].tremolo_table_position +=
      ((g_channel_info[channel].tremolo_command >> 2) & 0x3C);

  set_total_level(channel, volume);
}

void volume_slide(uint8_t channel)
{
  if (g_step_data[channel].effect_data < 0x10)
  {
    if (g_channel_info[channel].volume >= (g_step_data[channel].effect_data & 0x0F))
      g_channel_info[channel].volume -= g_step_data[channel].effect_data & 0x0F;
    else
      g_channel_info[channel].volume = 0;
  }
  else
  {
    g_channel_info[channel].volume += ((g_step_data[channel].effect_data >> 4) & 0x0F);
    if (g_channel_info[channel].volume > MAX_VOLUME) g_channel_info[channel].volume = MAX_VOLUME;
  }

  set_total_level(channel, g_channel_info[channel].volume);
}

void set_sample_number(uint8_t channel, uint8_t wave_number)
{
  OPL_WAVE_WRITE(0x08 + channel, 0x7F + wave_number);
  g_player_interface->wait_for_opl_wave_load();
}

void set_frequency(uint8_t channel, uint16_t period)
{
  uint16_t pitch_index = 2 * (period - 108);
  OPL_WAVE_WRITE(0x38 + channel, g_pitch_table[pitch_index + 1]);
  OPL_WAVE_WRITE(0x20 + channel, g_pitch_table[pitch_index] | 0x01);
}

void set_total_level(uint8_t channel, uint8_t volume)
{
  OPL_WAVE_WRITE(0x50 + channel, (g_volume_table[volume] << 1) | 0x01);
}

void set_key_on(uint8_t channel, bool key_on)
{
  if (!key_on)
    OPL_WAVE_WRITE(0x68 + channel, 0x7F & g_pan_setting[channel]);
  else
    OPL_WAVE_WRITE(0x68 + channel, 0x80 | g_pan_setting[channel]);
}

#pragma restore