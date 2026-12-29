/*
 * S3M: Scream Tracker 3 (AdLib) player implementation for RoboPlay
 *
 * Only the nine AdLib melodic channels and AdLib instruments are played.
 */

#ifndef __S3M_H
#define __S3M_H

#include <stdbool.h>
#include <stdint.h>

/* =========================================================
 * Constants
 * ========================================================= */

#define S3M_PERIOD_TABLES   8  /* distinct instrument C2 speeds that are cached */
#define S3M_MAX_SEGMENTS    16 /* 256 KB */
#define S3M_MAX_INSTRUMENTS 99
#define S3M_MAX_PATTERNS    99
#define S3M_MAX_ORDERS      256
#define S3M_FILE_CHANNELS   32
#define S3M_OPL_CHANNELS    9
#define S3M_ROWS            64
#define S3M_HEADER_SIZE     0x60
#define S3M_TITLE_SIZE      28
#define S3M_INST_ADLIB      2 /* AdLib melodic */

#define S3M_C5_SPEED      8363
#define S3M_DEFAULT_SPEED 6
#define S3M_DEFAULT_TEMPO 125
#define S3M_MIN_TEMPO     32

/* 8363 * 1712 * 16 * 261625 / 133808 * 2^21 / 49716000 (period -> 2 * fnum) */
#define S3M_FNUM_NUMERATOR 18893688UL

#define CMD_SPEED         1  /* Axx */
#define CMD_ORDER_JUMP    2  /* Bxx */
#define CMD_PATTERN_BREAK 3  /* Cxx */
#define CMD_VOLUME_SLIDE  4  /* Dxy */
#define CMD_SLIDE_DOWN    5  /* Exx */
#define CMD_SLIDE_UP      6  /* Fxx */
#define CMD_PORTAMENTO    7  /* Gxx */
#define CMD_VIBRATO       8  /* Hxy */
#define CMD_ARPEGGIO      10 /* Jxy */
#define CMD_VIBRATO_SLIDE 11 /* Kxy */
#define CMD_PORTA_SLIDE   12 /* Lxy */
#define CMD_SPECIAL       19 /* Sxy */
#define CMD_TEMPO         20 /* Txx */
#define CMD_FINE_VIBRATO  21 /* Uxy */

static const uint16_t g_period_table[12] = {1712, 1616, 1524, 1440, 1356, 1280,
                                            1208, 1140, 1076, 1016, 960,  907};

/* Per block b, with N = S3M_FNUM_NUMERATOR >> b:
   lowest period that fits (N / 2047 + 1), N >> 11 and the low 11 bits of N */
static const uint16_t g_block_period[8]    = {9230, 4615, 2308, 1154, 577, 289, 145, 73};
static const uint16_t g_block_remainder[8] = {9225, 4612, 2306, 1153, 576, 288, 144, 72};
static const uint16_t g_block_low[8]       = {28416, 46976, 23488, 11744, 38624, 19296, 9632, 4800};

uint16_t g_div_divisor, g_div_remainder, g_div_low;

static const uint8_t g_vibrato_table[32] = {1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11,
                                            12, 13, 14, 15, 16, 16, 15, 14, 13, 12, 11,
                                            10, 9,  8,  7,  6,  5,  4,  3,  2,  1};

static const uint8_t g_op_offset[S3M_OPL_CHANNELS] = {0x00, 0x01, 0x02, 0x08, 0x09,
                                                      0x0A, 0x10, 0x11, 0x12};

/* =========================================================
 * Data structures
 * ========================================================= */

typedef struct
{
  bool     valid; /* AdLib instrument */
  uint8_t  data[11];
  uint8_t  volume;
  uint16_t c2spd;
  uint8_t  table; /* period table, S3M_PERIOD_TABLES = not cached */
} S3M_INSTRUMENT;

typedef struct
{
  uint8_t note; /* 0-11, 14 = key off, 15 = none */
  uint8_t oct;
  uint8_t instrument;
  uint8_t volume;  /* 0xFF = none */
  uint8_t command; /* 0xFF = none */
  uint8_t info;
} S3M_EVENT;

typedef struct
{
  uint16_t period, nextperiod;
  uint8_t  note, oct, vol, inst, fx, info, dualinfo, trigger;
  bool     key;

  /* What the OPL currently holds, to avoid repeating work */
  uint8_t  loaded_inst; /* instrument + 1, 0 = none */
  uint16_t reg_period;
  uint8_t  reg_key; /* 0x20 or 0, 0xFF = registers need writing */
} S3M_CHANNEL;

/* Read position in the segmented song data */
typedef struct
{
  uint8_t  segment;
  uint16_t offset;
} S3M_CURSOR;

/* =========================================================
 * Player globals
 * ========================================================= */

/* Song data */
uint8_t g_segments[S3M_MAX_SEGMENTS];
uint8_t g_segment_count;
uint8_t g_current_segment;
bool    g_segment_valid;

/* Periods before the octave shift, one table per C2 speed */
uint32_t g_period_cache[S3M_PERIOD_TABLES][12];
uint16_t g_table_c2spd[S3M_PERIOD_TABLES];
uint8_t  g_table_count;

/* Tempo that update() is called at: the highest one used by the song */
uint8_t g_rate_tempo;

/* Header information */
char           g_title[S3M_TITLE_SIZE + 1];
char           g_description[32];
uint16_t       g_order_count;
uint8_t        g_instrument_count;
uint8_t        g_pattern_count;
uint8_t        g_initial_speed;
uint8_t        g_initial_tempo;
uint8_t        g_orders[S3M_MAX_ORDERS];
uint16_t       g_pattern_pointers[S3M_MAX_PATTERNS];
S3M_INSTRUMENT g_instruments[S3M_MAX_INSTRUMENTS];

/* File channel to OPL channel, only for the AdLib melodic channels */
uint8_t g_map_count;
uint8_t g_map_file[S3M_FILE_CHANNELS];
uint8_t g_map_opl[S3M_FILE_CHANNELS];

/* Pattern reader: position of row g_read_row of pattern g_read_pattern */
S3M_CURSOR g_cursor;
uint16_t   g_bytes_left;
uint8_t    g_read_pattern;
uint8_t    g_read_row;
S3M_EVENT  g_events[S3M_FILE_CHANNELS];

/* Playback state */
S3M_CHANNEL g_channels[S3M_OPL_CHANNELS];
uint8_t     g_row, g_order, g_speed, g_tempo, g_loop_start, g_loop_count;
uint16_t    g_delay;
uint16_t    g_tempo_accumulator;
bool        g_song_end;

/* =========================================================
 * Function declarations
 * ========================================================= */

static void     select_segment(const uint8_t segment);
static void     seek_paragraph(S3M_CURSOR *cursor, const uint16_t paragraph);
static uint8_t  next_byte(S3M_CURSOR *cursor);
static uint16_t next_word(S3M_CURSOR *cursor);
static bool     read_file(const char *const file_name);
static void     write_opl(const uint8_t reg, const uint8_t value);
static void     reset_opl(void);
static void     play_tick(void);
static uint8_t  find_highest_tempo(void);
static uint8_t  period_table(const uint16_t c2spd);
static uint32_t base_period(const uint16_t c2spd, const uint8_t semitone);
static bool     load_instruments(const uint16_t *pointers);

#endif /* __S3M_H */