/*
 * AMD: AMUSiC Adlib Tracker player implementation for RoboPlay
 */

#ifndef __AMD_H
#define __AMD_H

#include <stdint.h>
#include <stdbool.h>

/* =========================================================
 * Constants
 * ========================================================= */

#define NAME_SIZE            24
#define INSTRUMENT_NAME_SIZE 23
#define INSTRUMENT_DATA_SIZE 11
#define ID_SIZE              9
#define EVENT_SIZE           3

#define NUMBER_OF_CHANNELS    9
#define NUMBER_OF_INSTRUMENTS 26
#define NUMBER_OF_PATTERNS    128

#define NORMAL_MODULE 0x10
#define PACKED_MODULE 0x11

#define READ_BUFFER_SIZE 512

#define PATTERNS_PER_SEGMENT 9

#define MAX_PATTERN_NUMBER 127
#define MAX_PATTERN_LINE   63

#define MAX_VOLUME 63

#define DEFAULT_REFRESH 50.0
#define DEFAULT_SPEED   6

#define FREQ_START 0x156
#define FREQ_END   0x2ae
#define FREQ_RANGE (FREQ_END - FREQ_START)

#define CMD_ARPEGGIO        0x00
#define CMD_TONE_SLIDE_UP   0x01
#define CMD_TONE_SLIDE_DOWN 0x02
#define CMD_INTENSITY       0x03
#define CMD_SET_VOL         0x04
#define CMD_JUMP_TO_PATTERN 0x05
#define CMD_PATTERN_BREAK   0x06
#define CMD_SET_SPEED       0x07
#define CMD_PORTAMENTO      0x08
#define CMD_EXTENDED        0x09

#define CMD_EXT_CELL_TREMOLO        0x00
#define CMD_EXT_CELL_VIBRATO        0x01
#define CMD_EXT_SLIDE_VOL_UP_FAST   0x02
#define CMD_EXT_SLIDE_VOL_DOWN_FAST 0x03
#define CMD_EXT_SLIDE_VOL_UP_FINE   0x04
#define CMD_EXT_SLIDE_VOL_DOWN_FINE 0x05

// Volume table mapping 0-63 volume levels to OPL register values
const uint8_t g_volume_table[] = {
    0 / 31,    95 / 31,   182 / 31,  262 / 31,  336 / 31,  405 / 31,  470 / 31,  530 / 31,
    587 / 31,  641 / 31,  693 / 31,  741 / 31,  788 / 31,  832 / 31,  875 / 31,  916 / 31,
    955 / 31,  993 / 31,  1029 / 31, 1064 / 31, 1098 / 31, 1131 / 31, 1163 / 31, 1193 / 31,
    1223 / 31, 1252 / 31, 1280 / 31, 1308 / 31, 1335 / 31, 1360 / 31, 1386 / 31, 1410 / 31,
    1435 / 31, 1458 / 31, 1481 / 31, 1504 / 31, 1526 / 31, 1547 / 31, 1568 / 31, 1589 / 31,
    1609 / 31, 1629 / 31, 1648 / 31, 1667 / 31, 1686 / 31, 1704 / 31, 1722 / 31, 1740 / 31,
    1757 / 31, 1774 / 31, 1791 / 31, 1808 / 31, 1824 / 31, 1840 / 31, 1856 / 31, 1871 / 31,
    1887 / 31, 1902 / 31, 1916 / 31, 1931 / 31, 1945 / 31, 1960 / 31, 1974 / 31, 1980 / 31};

/* =========================================================
 * Data structures
 * ========================================================= */

// Structure representing an AMD instrument
typedef struct
{
  char    name[INSTRUMENT_NAME_SIZE];
  uint8_t data[INSTRUMENT_DATA_SIZE];
} AMD_INSTRUMENT;

// Structure representing the header of an AMD file
typedef struct
{
  char title[NAME_SIZE];
  char author[NAME_SIZE];

  AMD_INSTRUMENT instruments[NUMBER_OF_INSTRUMENTS];

  uint8_t length;
  uint8_t max_pattern_number;
  uint8_t patterns[NUMBER_OF_PATTERNS];

  uint8_t id[ID_SIZE];
  uint8_t version; // 0x10 = normal module, 0x11 = packed module
} AMD_HEADER;

// Structure representing a single event in an AMD pattern
typedef struct
{
  uint8_t data_1;
  uint8_t data_2;
  uint8_t data_3;
} AMD_EVENT;

// Structure representing a pattern in an AMD file
typedef struct
{
  AMD_EVENT lines[MAX_PATTERN_LINE + 1][NUMBER_OF_CHANNELS];
} AMD_PATTERN;

// Structure representing a data segment in memory, which can be allocated and activated
typedef struct
{
  bool    isAllocated;
  uint8_t allocated_segment;
} DATA_SEGMENT;

// Structure representing the current event being processed for a channel
typedef struct
{
  uint8_t pitch;
  uint8_t octave;
  uint8_t instrument;
  uint8_t command;
  uint8_t parameters;
} AMD_CURRENT_EVENT;

// Structure representing the last event processed for a channel, including its state
typedef struct
{
  uint8_t instrument;
  uint8_t volume;
  uint8_t pitch;
  uint8_t octave;

  int16_t frequency;
  int16_t portamento_frequency;

  uint8_t arpeggio;

  uint8_t command;
  uint8_t parameters;

  uint8_t carrier_volume;
  uint8_t modulator_volume;

  /* derived values, so they are not recalculated on every tick */
  const uint8_t *data;    /* instrument data, valid when instrument != 0 */
  uint8_t        tens;    /* parameters / 10 */
  uint8_t        ones;    /* parameters % 10 */
  uint8_t        index;   /* channel number */
  uint8_t        op;      /* operator offset of the channel */
  uint8_t        car_out; /* level registers as last written ... */
  uint8_t        mod_out;
  bool           levels_known; /* ... if this is set */
} AMD_LAST_EVENT;

/* =========================================================
 * Player Globals
 * ========================================================= */

char g_song_name[NAME_SIZE + 1];
char g_author[NAME_SIZE + 1];

AMD_HEADER g_amd_header;
uint16_t   g_track_order[NUMBER_OF_PATTERNS][NUMBER_OF_CHANNELS];
uint16_t   g_number_of_tracks;

DATA_SEGMENT g_segments[MAX_PATTERN_NUMBER + 1];

/* where each pattern lives, calculated once by load() */
uint8_t  g_pattern_segment[NUMBER_OF_PATTERNS];
uint16_t g_pattern_address[NUMBER_OF_PATTERNS];

float   g_refresh;
uint8_t g_speed;
uint8_t g_delay;

uint8_t g_position;
int8_t  g_row;

bool    g_break_state;
uint8_t g_break_line;
uint8_t g_break_pattern;

uint8_t g_regbd;

AMD_CURRENT_EVENT g_current_event;
AMD_LAST_EVENT    g_last_events[NUMBER_OF_CHANNELS];

/*
 * Buffered file reading, used while loading packed modules.
 * The buffer must live in normal (non-mapped) memory, so that it stays
 * visible while pattern segments are switched in and out.
 */
static uint8_t  s_read_buffer[READ_BUFFER_SIZE];
static uint16_t s_read_pos;
static uint16_t s_read_len;

/* =========================================================
 * Function declarations
 * ========================================================= */

static uint8_t read_byte(void);

static void prepare_track_order(void);
static void channel_update(AMD_LAST_EVENT *c);
static void channel_set_volume(AMD_LAST_EVENT *c);
static void channel_play_note(AMD_LAST_EVENT *c);

static void handle_fx(void);
static void arpeggio(AMD_LAST_EVENT *c);
static void tone_portamento(AMD_LAST_EVENT *c);
static void slide_frequency_up(AMD_LAST_EVENT *c);
static void slide_frequency_down(AMD_LAST_EVENT *c);
static void jump_pattern(void);
static void pattern_break(void);
static void set_song_speed(void);
static void set_carrier_modulator_volume(AMD_LAST_EVENT *c);
static void extended_command(AMD_LAST_EVENT *c);
static void slide_volume_up(AMD_LAST_EVENT *c);
static void slide_volume_down(AMD_LAST_EVENT *c);

static uint16_t get_frequency(const uint8_t pitch, const uint8_t octave);
static void     set_frequency(const uint8_t channel, int16_t frequency);

#endif /* __AMD_H */