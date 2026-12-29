/*
 * S3M: Scream Tracker 3 (AdLib) player implementation for RoboPlay
 *
 * Only the nine AdLib melodic channels and AdLib instruments are played.
 */

#include <string.h>
#include <stdint.h>

#include "opl.h"
#include "player_interface.h"
#include "s3m.h"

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
  return "S3M AdLib Player v1.0 by RoboSoft";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
const char *get_song_title(void)
{
  if (g_title[0]) return g_title;
  return "-";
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
  return g_description;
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
  return 1;
}

/* =========================================================
 * Player interface: get_refresh_rate
 *
 * Returns the playback refresh rate required by this player in Hz.
 * ========================================================= */
float get_refresh_rate(void)
{
  return (float) g_rate_tempo / 2.5f;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified S3M file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char *const file_name)
{
  S3M_CURSOR cursor;
  uint16_t   instrument_pointers[S3M_MAX_INSTRUMENTS];
  uint8_t    header[S3M_HEADER_SIZE];
  uint16_t   i;
  uint8_t    j;

  g_segment_valid = false;
  if (!read_file(file_name)) return false;

  seek_paragraph(&cursor, 0);
  for (i = 0; i < S3M_HEADER_SIZE; i++)
    header[i] = next_byte(&cursor);

  if (header[0x1C] != 0x1A || header[0x1D] != 16 || memcmp(&header[0x2C], "SCRM", 4)) return false;

  g_order_count = header[0x20] | ((uint16_t) header[0x21] << 8);
  if (g_order_count > S3M_MAX_ORDERS) return false;
  if (header[0x23] || header[0x22] > S3M_MAX_INSTRUMENTS) return false;
  if (header[0x25] || header[0x24] > S3M_MAX_PATTERNS) return false;
  g_instrument_count = header[0x22];
  g_pattern_count    = header[0x24];

  g_initial_speed = header[0x31] ? header[0x31] : S3M_DEFAULT_SPEED;
  g_initial_tempo = header[0x32] >= S3M_MIN_TEMPO ? header[0x32] : S3M_DEFAULT_TEMPO;

  memcpy(g_title, header, S3M_TITLE_SIZE);
  g_title[S3M_TITLE_SIZE] = '\0';

  /* Channel settings 16-24 are the AdLib melodic voices, bit 7 = disabled */
  g_map_count = 0;
  for (j = 0; j < S3M_FILE_CHANNELS; j++)
  {
    uint8_t setting = header[0x40 + j];

    if (setting < 16 || setting >= 16 + S3M_OPL_CHANNELS) continue;
    g_map_file[g_map_count] = j;
    g_map_opl[g_map_count]  = setting - 16;
    g_map_count++;
  }
  if (!g_map_count) return false;

  for (i = 0; i < g_order_count; i++)
    g_orders[i] = next_byte(&cursor);
  for (j = 0; j < g_instrument_count; j++)
    instrument_pointers[j] = next_word(&cursor);
  for (j = 0; j < g_pattern_count; j++)
    g_pattern_pointers[j] = next_word(&cursor);

  if (!load_instruments(instrument_pointers)) return false; /* sample based module */

  g_rate_tempo = find_highest_tempo();

  /* Tracker version, e.g. 0x1320 = 3.20 */
  strcpy(g_description, "Scream Tracker 3.00, AdLib");
  g_description[17] = '0' + (header[0x28] >> 4);
  g_description[18] = '0' + (header[0x28] & 0x0F);

  g_player_interface->use_audio_type(AUDIO_TYPE_OPL2);
  return true;
}

/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(const uint8_t subsong)
{
  (void) subsong;

  reset_opl();

  memset(g_channels, 0, sizeof(g_channels));
  g_row = g_order = g_loop_start = g_loop_count = 0;
  g_delay                                       = 0;
  g_speed                                       = g_initial_speed;
  g_tempo                                       = g_initial_tempo;
  g_tempo_accumulator                           = 0;
  g_song_end                                    = false;
  g_read_pattern                                = 0xFF;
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
  g_segment_valid = false; /* others may have remapped the window */

  g_tempo_accumulator += g_tempo;
  if (g_tempo_accumulator >= g_rate_tempo)
  {
    g_tempo_accumulator -= g_rate_tempo;
    play_tick();
  }

  return !g_song_end;
}

/* =========================================================
 * Support functions
 * ========================================================= */

/* =========================================================
 * File / memory helpers
 * ========================================================= */

static void select_segment(const uint8_t segment)
{
  if (!g_segment_valid || segment != g_current_segment)
  {
    g_player_interface->memory_activate_segment(segment);
    g_current_segment = segment;
    g_segment_valid   = true;
  }
}

/* S3M pointers are in units of 16 bytes: 1024 of them per segment */
static void seek_paragraph(S3M_CURSOR *cursor, const uint16_t paragraph)
{
  uint16_t segment = paragraph >> 10;

  cursor->segment = segment < S3M_MAX_SEGMENTS ? (uint8_t) segment : S3M_MAX_SEGMENTS;
  cursor->offset  = (paragraph & 0x3FF) << 4;
}

static uint8_t next_byte(S3M_CURSOR *cursor)
{
  uint8_t value;

  if (cursor->segment >= g_segment_count) return 0;

  select_segment(g_segments[cursor->segment]);
  value = *(uint8_t *) (SONG_BASE_ADDRESS + cursor->offset);

  if (++cursor->offset == SONG_DATA_SIZE)
  {
    cursor->offset = 0;
    cursor->segment++;
  }
  return value;
}

static uint16_t next_word(S3M_CURSOR *cursor)
{
  uint8_t low = next_byte(cursor);
  return low | ((uint16_t) next_byte(cursor) << 8);
}

static bool read_file(const char *const file_name)
{
  uint16_t offset = 0;
  uint16_t bytes_read;
  bool     complete = true;

  g_segments[0]   = g_player_interface->memory_get_initial_segment();
  g_segment_count = 1;

  g_player_interface->file_open(file_name);
  select_segment(g_segments[0]);

  for (;;)
  {
    bytes_read = g_player_interface->file_read_to_segment(offset, SONG_DATA_SIZE - offset);
    if (!bytes_read) break;

    offset += bytes_read;
    if (offset == SONG_DATA_SIZE)
    {
      if (g_segment_count >= S3M_MAX_SEGMENTS)
      {
        complete = false;
        break;
      }
      g_segments[g_segment_count] = g_player_interface->memory_allocate_segment();
      select_segment(g_segments[g_segment_count++]);
      offset = 0;
    }
  }

  g_player_interface->file_close();

  return complete && (g_segment_count > 1 || offset >= S3M_HEADER_SIZE);
}

static uint32_t base_period(const uint16_t c2spd, const uint8_t semitone)
{
  return ((uint32_t) S3M_C5_SPEED * 32 * g_period_table[semitone]) / c2spd;
}

/* Find or build the period table for a C2 speed. These divisions are done
   here so that no note needs one during playback. */
static uint8_t period_table(const uint16_t c2spd)
{
  uint8_t t, i;

  for (t = 0; t < g_table_count; t++)
    if (g_table_c2spd[t] == c2spd) return t;

  if (g_table_count >= S3M_PERIOD_TABLES) return S3M_PERIOD_TABLES;

  for (i = 0; i < 12; i++)
    g_period_cache[g_table_count][i] = base_period(c2spd, i);
  g_table_c2spd[g_table_count] = c2spd;
  return g_table_count++;
}

/* Returns true if the module has at least one AdLib instrument */
static bool load_instruments(const uint16_t *pointers)
{
  S3M_CURSOR cursor;
  uint8_t    raw[34];
  uint8_t    i, j;
  bool       has_adlib = false;

  memset(g_instruments, 0, sizeof(g_instruments));
  g_table_count = 0;
  for (j = 0; j < g_instrument_count; j++)
  {
    S3M_INSTRUMENT *instrument = &g_instruments[j];
    uint16_t        c2spd;

    seek_paragraph(&cursor, pointers[j]);
    for (i = 0; i < sizeof(raw); i++)
      raw[i] = next_byte(&cursor);

    if (raw[0] != S3M_INST_ADLIB) continue;

    instrument->valid = true;
    memcpy(instrument->data, &raw[16], sizeof(instrument->data));
    instrument->volume = raw[28] > 63 ? 63 : raw[28];

    c2spd = raw[32] | ((uint16_t) raw[33] << 8);
    if (!c2spd)
      c2spd = S3M_C5_SPEED;
    else if (c2spd < 1024)
      c2spd = 1024;
    instrument->c2spd = c2spd;
    instrument->table = period_table(c2spd);
    has_adlib         = true;
  }
  return has_adlib;
}

/* =========================================================
 * Pattern reader
 * ========================================================= */

static uint8_t pattern_byte(void)
{
  if (!g_bytes_left) return 0;
  g_bytes_left--;
  return next_byte(&g_cursor);
}

/* Move past the next row without unpacking it */
static void skip_row(void)
{
  uint8_t token;

  while ((token = pattern_byte()) != 0)
  {
    uint8_t length = 0;

    if (token & 0x20) length = 2;
    if (token & 0x40) length++;
    if (token & 0x80) length += 2;
    while (length--)
      pattern_byte();
  }
}

/* Unpack the next row into g_events */
static void unpack_row(void)
{
  uint8_t token;
  uint8_t i;

  /* Only the channels that are played need to be cleared */
  for (i = 0; i < g_map_count; i++)
  {
    S3M_EVENT *event = &g_events[g_map_file[i]];

    event->note       = 15;
    event->oct        = 15;
    event->instrument = 0;
    event->volume     = 0xFF;
    event->command    = 0xFF;
    event->info       = 0;
  }

  while ((token = pattern_byte()) != 0)
  {
    S3M_EVENT *event = &g_events[token & 0x1F];

    if (token & 0x20)
    {
      uint8_t value     = pattern_byte();
      event->note       = value & 0x0F;
      event->oct        = value >> 4;
      event->instrument = pattern_byte();
    }
    if (token & 0x40) event->volume = pattern_byte();
    if (token & 0x80)
    {
      event->command = pattern_byte();
      event->info    = pattern_byte();
    }
  }
}

/* Unpack the given row. Going back or changing pattern restarts at the top. */
static void read_row(const uint8_t pattern, const uint8_t row)
{
  if (pattern != g_read_pattern || row < g_read_row)
  {
    g_read_pattern = pattern;
    g_read_row     = 0;
    g_bytes_left   = 0;

    if (g_pattern_pointers[pattern]) /* 0 = empty pattern */
    {
      seek_paragraph(&g_cursor, g_pattern_pointers[pattern]);
      g_bytes_left = next_word(&g_cursor);
    }
  }

  while (g_read_row < row)
  {
    skip_row();
    g_read_row++;
  }
  unpack_row();
  g_read_row++;
}

/* Walk all patterns once to find the fastest tempo the song sets */
static uint8_t find_highest_tempo(void)
{
  uint8_t highest = g_initial_tempo;
  uint8_t pattern, token;

  for (pattern = 0; pattern < g_pattern_count; pattern++)
  {
    if (!g_pattern_pointers[pattern]) continue;

    seek_paragraph(&g_cursor, g_pattern_pointers[pattern]);
    g_bytes_left = next_word(&g_cursor);

    while (g_bytes_left)
    {
      token = pattern_byte();
      if (token & 0x20)
      {
        pattern_byte();
        pattern_byte();
      }
      if (token & 0x40) pattern_byte();
      if (token & 0x80)
      {
        uint8_t command = pattern_byte();
        uint8_t info    = pattern_byte();

        if (command == CMD_TEMPO && info > highest) highest = info;
      }
    }
  }
  return highest;
}

/* =========================================================
 * OPL helpers
 * ========================================================= */

static void reset_opl(void)
{
  OPL_1_WRITE(OPL_REG_TEST, 0x20); /* enable waveform select */
  OPL_1_WRITE(OPL_REG_KBD_SPLIT, 0x00);
  OPL_1_WRITE(OPL_REG_PERCUSSION, 0x00);

  for (uint8_t i = 0; i < S3M_OPL_CHANNELS; i++)
  {
    OPL_1_WRITE(OPL_REG_KSL_LEVEL + g_op_offset[i], 0x3F);
    OPL_1_WRITE(OPL_REG_KSL_LEVEL + OPL_CARRIER_OFFSET + g_op_offset[i], 0x3F);
    OPL_1_WRITE(OPL_REG_KEYON_BLOCK + i, 0x00);
  }
}

/* =========================================================
 * Note helpers
 * ========================================================= */

static uint16_t note_period(uint8_t semitone, const uint8_t oct, const uint8_t inst)
{
  const S3M_INSTRUMENT *instrument = &g_instruments[inst];
  uint8_t               shift      = oct + 1;
  uint32_t              period;

  while (semitone >= 12)
  {
    semitone -= 12;
    shift++;
  }
  if (shift > 8)
  {
    shift    = 8;
    semitone = 11;
  }

  if (instrument->valid && instrument->table < S3M_PERIOD_TABLES)
    period = g_period_cache[instrument->table][semitone];
  else
    period = base_period(instrument->c2spd ? instrument->c2spd : S3M_C5_SPEED, semitone);

  while (shift--)
    period >>= 1;

  if (!period) return 1;
  return period > 0xFFFF ? 0xFFFF : (uint16_t) period;
}

/* Scale a total level register value with the channel volume */
static uint8_t scale_level(const uint8_t level, const uint8_t volume)
{
  const uint16_t value = 63 * 63 - (uint16_t) (~level & 63) * volume;

  /* (value + 1 + (value >> 6)) >> 6 equals value / 63 for 0..3969 */
  return (uint8_t) ((value + 1 + (value >> 6)) >> 6) + (level & 0xC0);
}

static void set_volume(const uint8_t chan)
{
  const S3M_INSTRUMENT *instrument = &g_instruments[g_channels[chan].inst];
  const uint8_t         volume     = g_channels[chan].vol;

  if (!instrument->valid) return;

  /* Levels of another instrument than the loaded one: reload that one later */
  if (g_channels[chan].loaded_inst != g_channels[chan].inst + 1) g_channels[chan].loaded_inst = 0;

  OPL_1_WRITE(OPL_REG_KSL_LEVEL + OPL_CARRIER_OFFSET + g_op_offset[chan],
              scale_level(instrument->data[3], volume));
  if (instrument->data[10] & 1) /* additive: modulator is audible too */
    OPL_1_WRITE(OPL_REG_KSL_LEVEL + g_op_offset[chan], scale_level(instrument->data[2], volume));
}

/* Divides g_div_remainder:g_div_low (11 bits, left aligned) by g_div_divisor,
   leaving the 11 bit quotient in g_div_low. Needs remainder < divisor < 0x8000. */
static void divide_11_bits(void) __naked
{
  // clang-format off
  __asm
    ld   hl, (_g_div_remainder)
    ld   de, (_g_div_divisor)
    ld   bc, (_g_div_low)
    ld   a, #11
  00001$:
    sla  c
    rl   b             ; next dividend bit into carry
    adc  hl, hl        ; never carries out, so carry is clear for sbc
    sbc  hl, de
    jr   c, 00002$
    inc  c             ; quotient bit, fills BC from the bottom
    jp   00003$
  00002$:
    add  hl, de
  00003$:
    dec  a
    jr   nz, 00001$
    ld   (_g_div_low), bc
    ret
  __endasm;
  // clang-format on
}

/* S3M_FNUM_NUMERATOR / period as block and F-number. The tables hold the
   numerator for each block, so no 32 bit arithmetic is needed. */
static uint16_t period_to_opl(const uint16_t period)
{
  uint8_t  block = 0;
  uint16_t quotient;

  while (block < 7 && period < g_block_period[block])
    block++;

  if (period < g_block_period[block])
    quotient = 1023; /* above the highest note */
  else
  {
    if (period < 0x8000)
    {
      g_div_divisor   = period;
      g_div_remainder = g_block_remainder[block];
      g_div_low       = g_block_low[block];
      divide_11_bits();
      quotient = g_div_low;
    }
    else /* only reached by extreme downward slides */
      quotient = (uint16_t) (S3M_FNUM_NUMERATOR / period);

    quotient = (quotient + 1) >> 1;
    if (quotient > 1023) quotient = 1023;
  }

  return quotient | ((uint16_t) block << 10);
}

static void set_frequency(const uint8_t chan)
{
  S3M_CHANNEL   *c      = &g_channels[chan];
  const uint16_t period = c->period;
  const uint8_t  key    = c->key ? 0x20 : 0;
  uint16_t       value  = 0;

  if (period == c->reg_period && key == c->reg_key) return; /* nothing changes */
  c->reg_period = period;
  c->reg_key    = key;

  if (period) value = period_to_opl(period);

  OPL_1_WRITE(OPL_REG_FNUM_LOW + chan, value & 0xFF);
  OPL_1_WRITE(OPL_REG_KEYON_BLOCK + chan, (uint8_t) (value >> 8) | key);
}

static void play_note(const uint8_t chan)
{
  S3M_CHANNEL          *c          = &g_channels[chan];
  const S3M_INSTRUMENT *instrument = &g_instruments[c->inst];
  const uint8_t         op         = g_op_offset[chan];
  const uint8_t        *data       = instrument->data;

  if (!instrument->valid) return;

  OPL_1_WRITE(OPL_REG_KEYON_BLOCK + chan, 0); /* stop old note */

  if (c->loaded_inst != c->inst + 1) /* the channel keeps its instrument */
  {
    c->loaded_inst = c->inst + 1;
    OPL_1_WRITE(OPL_REG_AM_VIB + op, data[0]);
    OPL_1_WRITE(OPL_REG_AM_VIB + OPL_CARRIER_OFFSET + op, data[1]);
    OPL_1_WRITE(OPL_REG_KSL_LEVEL + op, data[2]);
    OPL_1_WRITE(OPL_REG_ATTACK_DECAY + op, data[4]);
    OPL_1_WRITE(OPL_REG_ATTACK_DECAY + OPL_CARRIER_OFFSET + op, data[5]);
    OPL_1_WRITE(OPL_REG_SUSTAIN_RELEASE + op, data[6]);
    OPL_1_WRITE(OPL_REG_SUSTAIN_RELEASE + OPL_CARRIER_OFFSET + op, data[7]);
    OPL_1_WRITE(OPL_REG_WAVE_SELECT + op, data[8]);
    OPL_1_WRITE(OPL_REG_WAVE_SELECT + OPL_CARRIER_OFFSET + op, data[9]);
    OPL_1_WRITE(OPL_REG_FEEDBACK_CONNECTION + chan, data[10]);
  }

  set_volume(chan); /* writes the carrier level */
  c->key     = true;
  c->reg_key = 0xFF; /* the key off above must be undone */
  set_frequency(chan);
}

/* =========================================================
 * Effects
 * ========================================================= */

/* Positive amount raises the pitch, so the period drops */
static void slide_period(const uint8_t chan, const int16_t amount)
{
  uint16_t period = g_channels[chan].period;

  if (!period || !amount) return;

  if (amount > 0)
    period = period > (uint16_t) amount ? period - amount : 1;
  else
    period = period < (uint16_t) (0xFFFF + amount) ? period - amount : 0xFFFF;

  g_channels[chan].period = period;
}

static void slide_up(const uint8_t chan, const uint8_t amount)
{
  slide_period(chan, (int16_t) amount * 4);
}

static void slide_down(const uint8_t chan, const uint8_t amount)
{
  slide_period(chan, -(int16_t) amount * 4);
}

static void vibrato(const uint8_t chan, const uint8_t info)
{
  uint8_t       count   = info >> 4;
  const uint8_t depth   = 16 - ((info & 0x0F) >> 1); /* 9..16 */
  uint8_t       trigger = g_channels[chan].trigger;
  int16_t       amount  = 0;

  while (count--)
  {
    trigger = (trigger + 1) & 63;

    /* The table holds 1..16 and depth is at least 9, so table / depth is 0 or 1 */
    if (g_vibrato_table[(trigger + 16) & 31] >= depth)
    {
      if (trigger >= 16 && trigger < 48)
        amount -= 4;
      else
        amount += 4;
    }
  }
  g_channels[chan].trigger = trigger;
  slide_period(chan, amount);
  set_frequency(chan);
}

static void tone_portamento(const uint8_t chan, const uint8_t info)
{
  S3M_CHANNEL *c = &g_channels[chan];

  if (!c->nextperiod) return;

  if (c->period > c->nextperiod)
  {
    slide_up(chan, info);
    if (c->period < c->nextperiod) c->period = c->nextperiod;
  }
  else if (c->period < c->nextperiod)
  {
    slide_down(chan, info);
    if (c->period > c->nextperiod) c->period = c->nextperiod;
  }
  set_frequency(chan);
}

static void arpeggio(const uint8_t chan)
{
  S3M_CHANNEL *c    = &g_channels[chan];
  uint16_t     base = c->period;

  if (c->trigger <= 2)
  {
    uint8_t offset = 0;
    uint8_t note;

    if (c->trigger == 1) offset = c->info >> 4;
    if (c->trigger == 2) offset = c->info & 0x0F;
    note      = c->note + offset;
    c->period = note_period(note, c->oct, c->inst);
  }
  if (++c->trigger > 2) c->trigger = 0;

  set_frequency(chan);
  c->nextperiod = base;
  c->period     = base;
}

static void volume_slide(const uint8_t chan)
{
  S3M_CHANNEL  *c    = &g_channels[chan];
  const uint8_t info = c->info;

  if (info <= 0x0F) /* slide down */
    c->vol = c->vol > info ? c->vol - info : 0;
  if (!(info & 0x0F)) /* slide up */
  {
    c->vol += info >> 4;
    if (c->vol > 63) c->vol = 63;
  }
  set_volume(chan);
}

/* Effects that run on every tick */
static void tick_effects(void)
{
  uint8_t chan;

  for (chan = 0; chan < S3M_OPL_CHANNELS; chan++)
  {
    S3M_CHANNEL  *c    = &g_channels[chan];
    const uint8_t info = c->info;

    switch (c->fx)
    {
    case CMD_VOLUME_SLIDE:
      volume_slide(chan);
      break;

    case CMD_SLIDE_DOWN:
      if (info == 0xF0 || info <= 0xE0)
      {
        slide_down(chan, info);
        set_frequency(chan);
      }
      break;

    case CMD_SLIDE_UP:
      if (info == 0xF0 || info <= 0xE0)
      {
        slide_up(chan, info);
        set_frequency(chan);
      }
      break;

    case CMD_PORTAMENTO:
      tone_portamento(chan, c->dualinfo);
      break;

    case CMD_VIBRATO:
      vibrato(chan, c->dualinfo);
      break;

    case CMD_ARPEGGIO:
      arpeggio(chan);
      break;

    case CMD_VIBRATO_SLIDE:
      vibrato(chan, c->dualinfo);
      volume_slide(chan);
      break;

    case CMD_PORTA_SLIDE:
      tone_portamento(chan, c->dualinfo);
      volume_slide(chan);
      break;

    case CMD_FINE_VIBRATO:
      vibrato(chan, info >> 2);
      break;
    }
  }
}

/* =========================================================
 * Row processing
 * ========================================================= */

/* Returns true if the command changed the play position */
static bool row_command(const uint8_t chan, const S3M_EVENT *event, const uint8_t row,
                        const bool jumped)
{
  S3M_CHANNEL  *c    = &g_channels[chan];
  const uint8_t info = c->info;
  const uint8_t low  = info & 0x0F;
  const uint8_t high = info >> 4;

  switch (c->fx)
  {
  case CMD_SPEED:
    if (info) g_speed = info;
    break;

  case CMD_ORDER_JUMP:
    if (info <= g_order) g_song_end = true;
    g_order = info;
    g_row   = 0;
    return true;

  case CMD_PATTERN_BREAK:
    if (jumped) break;
    g_row = high * 10 + low; /* parameter is decimal coded */
    if (g_row >= S3M_ROWS) g_row = 0;
    if (!++g_order) g_song_end = true;
    return true;

  case CMD_VOLUME_SLIDE:
    if (info > 0xF0) /* fine slide down */
      c->vol = c->vol > low ? c->vol - low : 0;
    if (low == 0x0F && high) /* fine slide up */
    {
      c->vol += high;
      if (c->vol > 63) c->vol = 63;
    }
    set_volume(chan);
    break;

  case CMD_SLIDE_DOWN:
  case CMD_SLIDE_UP:
    if (info > 0xE0 && info != 0xF0)
    {
      /* 0xFx = fine slide, 0xEx = extra fine slide */
      const uint8_t amount = info > 0xF0 ? low : low >> 2;

      if (c->fx == CMD_SLIDE_UP)
        slide_up(chan, amount);
      else
        slide_down(chan, amount);
      set_frequency(chan);
    }
    break;

  case CMD_PORTAMENTO:
  case CMD_VIBRATO:
    if (event->info) c->dualinfo = info;
    break;

  case CMD_ARPEGGIO:
    c->trigger = 0;
    break;

  case CMD_SPECIAL:
    if (high == 0x0E && low) g_delay = (uint16_t) g_speed * low - 1; /* pattern delay */
    if (info == 0xB0)
      g_loop_start = row;
    else if (high == 0x0B) /* pattern loop */
    {
      if (!g_loop_count)
        g_loop_count = low;
      else if (!--g_loop_count)
        break;
      g_row = g_loop_start;
      return true;
    }
    break;

  case CMD_TEMPO:
    if (info >= S3M_MIN_TEMPO) g_tempo = info;
    break;
  }
  return false;
}

static void play_event(const uint8_t chan, const S3M_EVENT *event)
{
  S3M_CHANNEL  *c            = &g_channels[chan];
  const uint8_t command      = event->command;
  const bool    was_vibrato  = c->fx == CMD_VIBRATO || c->fx == CMD_VIBRATO_SLIDE;
  const bool    is_vibrato   = command == CMD_VIBRATO || command == CMD_VIBRATO_SLIDE;
  const bool    has_inst     = event->instrument && event->instrument <= g_instrument_count;
  bool          trigger_note = false;

  if (event->note < 12)
  {
    uint8_t  inst   = has_inst ? event->instrument - 1 : c->inst;
    uint16_t period = note_period(event->note, event->oct, inst);

    if (command == CMD_PORTAMENTO || command == CMD_PORTA_SLIDE)
      c->nextperiod = period;
    else
    {
      c->note      = event->note;
      c->oct       = event->oct;
      c->period    = period;
      c->key       = true;
      trigger_note = true;
    }
  }

  if (event->note == 14) /* key off */
  {
    c->key = false;
    set_frequency(chan);
  }

  if (!was_vibrato && is_vibrato) c->nextperiod = c->period;
  if (event->note >= 14 && was_vibrato && !is_vibrato)
  {
    c->period = c->nextperiod;
    set_frequency(chan);
  }

  if (has_inst)
  {
    c->inst = event->instrument - 1;
    c->vol  = g_instruments[c->inst].volume;
    if (command != CMD_PORTAMENTO) trigger_note = true;
  }

  c->fx = command;
  if (event->info || command == CMD_SPEED || command == CMD_ORDER_JUMP ||
      command == CMD_PATTERN_BREAK || command == CMD_TEMPO)
    c->info = event->info;

  if (trigger_note) play_note(chan);

  if (event->volume != 0xFF)
  {
    c->vol = event->volume > 63 ? 63 : event->volume;
    set_volume(chan);
  }
}

static void play_tick(void)
{
  uint8_t pattern;
  uint8_t ends = 0;
  uint8_t row;
  uint8_t i;
  bool    jumped = false;

  tick_effects();

  if (g_delay)
  {
    g_delay--;
    return;
  }

  /* Find the next order with a valid pattern */
  for (;;)
  {
    pattern = g_order < g_order_count ? g_orders[g_order] : 0xFF;
    if (pattern < g_pattern_count) break;

    if (pattern != 0xFF && (uint16_t) g_order + 1 < g_order_count)
      g_order++; /* "++" marker or invalid pattern */
    else
    {
      g_order    = 0; /* "--" end of song */
      g_song_end = true;
      if (ends++) return; /* no valid pattern at all */
    }
  }

  row = g_row;
  read_row(pattern, row);

  for (i = 0; i < g_map_count; i++)
  {
    const S3M_EVENT *event = &g_events[g_map_file[i]];

    play_event(g_map_opl[i], event);
    if (row_command(g_map_opl[i], event, row, jumped)) jumped = true;
  }

  if (!g_delay) g_delay = g_speed - 1;

  if (!jumped && ++g_row >= S3M_ROWS)
  {
    g_row        = 0;
    g_loop_start = 0;
    if (!++g_order) g_song_end = true;
  }
}