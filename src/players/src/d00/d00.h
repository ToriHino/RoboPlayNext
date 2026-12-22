/*
 * D00: EdLib packed module player implementation for RoboPlay
 */

#ifndef _D00_H
#define _D00_H

#include <stdint.h>
#include "opl.h"

/* =========================================================
 * Constants
 * ========================================================= */

#define NR_OF_CHANNELS OPL_2_FM_CHANNELS

#define D00_NOTE_COUNT       12
#define D00_NAME_LENGTH      32
#define D00_HEADER_ID_LENGTH 6

/* Format-defined sentinel values for absent optional-effect data. */
#define NO_SPFX        0xffff
#define NO_LEVEL_PULSE 0xff

#define HIBYTE(val) (val >> 8)
#define LOBYTE(val) (val & 0xff)

#define D00_HEADER_SIGNATURE    "JCH\x26\x02\x66"
#define D00_DESCRIPTION_PADDING "\xff\xff"
/* In SPFX_DATA.instnr, the high bit selects an absolute (locked) pitch. */
#define D00_EFFECT_LOCKED_NOTE_FLAG 0x8000u
/* Packed order and pattern terminators from the D00 format. */
#define D00_PACKED_ORDER_END        0xfffeu
#define D00_PACKED_ORDER_JUMP       0xffffu
#define D00_PACKED_PATTERN_END      0xffffu
#define D00_HEADER_SIGNATURE_LENGTH (sizeof(D00_HEADER_SIGNATURE) - 1)
#define D00_FREQUENCY_LOW_MASK      0xff
#define D00_FORMAT_PADDING_BYTE     0xff
#define D00_LEVEL_UNCHANGED         0xff

/* D00 format version and event type constants */
enum
{
  /* File-format versions and packed note/effect values. */
  D00_VERSION_0 = 0,
  D00_VERSION_1 = 1,
  D00_VERSION_2 = 2,
  D00_VERSION_3 = 3,
  D00_VERSION_4 = 4,

  /* Note values used for REST, HOLD, key-off, and transpose-locked notes. */
  D00_NOTE_REST        = 0x00,
  D00_NOTE_HOLD        = 0x7e,
  D00_NOTE_KEY_OFF     = 0x80,
  D00_NOTE_LOCKED_FLAG = D00_NOTE_KEY_OFF,

  D00_FX_STOP           = 0x06,
  D00_FX_VIBRATO        = 0x07,
  D00_FX_V0_DURATION    = 0x08,
  D00_FX_VOLUME         = 0x09,
  D00_FX_SET_SPFX       = 0x0b,
  D00_FX_SET_INSTRUMENT = 0x0c,
  D00_FX_SLIDE_UP       = 0x0d,
  D00_FX_SLIDE_DOWN     = 0x0e,

  /* Packed-data masks, sentinels, and field shifts. */
  D00_VOLUME_MAX = 63,
  /* Special-effect record stores its instrument number in the low 12 bits. */
  D00_EFFECT_INSTRUMENT_MASK = 0x0fff,
  /* Order words at/above these high-byte values encode control commands. */
  D00_ORDER_CONTROL_FLAG            = 0x80,
  D00_ORDER_SPEED_FLAG              = 0x90,
  D00_ORDER_NEGATIVE_TRANSPOSE_FLAG = 0x0100,
  D00_ORDER_HIGH_BYTE_SHIFT         = 8,
  D00_EVENT_FX_SHIFT                = 12,
  D00_EFFECT_TRIGGER_SHIFT          = 9,
  D00_VIBRATO_DEPTH_SHIFT           = 8,
  D00_FEEDBACK_LEGACY_SHIFT         = 1,
  D00_TUNELEV_FEEDBACK_MASK         = 0x01,
  /* In v1+, count >= 0x40 denotes an effect; bit 5 marks a duration. */
  D00_PACKED_EVENT_FX_THRESHOLD  = 0x40,
  D00_PACKED_EVENT_DURATION_FLAG = 0x20,
  /* V0 uses counts 0 and 1 for transpose/no-retrigger behavior. */
  D00_PACKED_EVENT_V0_TRANSPOSE_THRESHOLD = 2,
  D00_PACKED_EVENT_V0_LEGATO              = 1,
  /* Newer versions use bit 7 internally; the low seven bits are the delay. */
  D00_PACKED_DELAY_MASK                  = 0x7f,
  D00_PACKED_BYTE_MASK                   = 0xff,
  D00_KEY_ON_FLAG                        = 0x20,
  D00_FREQUENCY_HIGH_MASK                = 0x1f,
  D00_FREQUENCY_OCTAVE_SHIFT             = 10,
  D00_FREQUENCY_SEMITONE_DIVISOR         = D00_NOTE_COUNT,
  D00_ARRANGEMENT_VOLUME_MASK            = 0x7f,
  D00_INSTRUMENT_SCALE_BY_CHANNEL_VOLUME = 0x01,
  D00_VIBRATO_FX_FLAG                    = 0x01,
  D00_SLIDE_FX_FLAG                      = 0x02,
  D00_NAME_LAST_INDEX                    = D00_NAME_LENGTH - 1,
  D00_LEGACY_DEFAULT_REFRESH             = 70
};

/* Precomputed OPL frequencies for every possible 8-bit note value. */
static const uint16_t note_table[256] = {
    340,   363,   385,   408,   432,   458,   485,   514,   544,   577,   611,   647,   1364,
    1387,  1409,  1432,  1456,  1482,  1509,  1538,  1568,  1601,  1635,  1671,  2388,  2411,
    2433,  2456,  2480,  2506,  2533,  2562,  2592,  2625,  2659,  2695,  3412,  3435,  3457,
    3480,  3504,  3530,  3557,  3586,  3616,  3649,  3683,  3719,  4436,  4459,  4481,  4504,
    4528,  4554,  4581,  4610,  4640,  4673,  4707,  4743,  5460,  5483,  5505,  5528,  5552,
    5578,  5605,  5634,  5664,  5697,  5731,  5767,  6484,  6507,  6529,  6552,  6576,  6602,
    6629,  6658,  6688,  6721,  6755,  6791,  7508,  7531,  7553,  7576,  7600,  7626,  7653,
    7682,  7712,  7745,  7779,  7815,  8532,  8555,  8577,  8600,  8624,  8650,  8677,  8706,
    8736,  8769,  8803,  8839,  9556,  9579,  9601,  9624,  9648,  9674,  9701,  9730,  9760,
    9793,  9827,  9863,  10580, 10603, 10625, 10648, 10672, 10698, 10725, 10754, 10784, 10817,
    10851, 10887, 11604, 11627, 11649, 11672, 11696, 11722, 11749, 11778, 11808, 11841, 11875,
    11911, 12628, 12651, 12673, 12696, 12720, 12746, 12773, 12802, 12832, 12865, 12899, 12935,
    13652, 13675, 13697, 13720, 13744, 13770, 13797, 13826, 13856, 13889, 13923, 13959, 14676,
    14699, 14721, 14744, 14768, 14794, 14821, 14850, 14880, 14913, 14947, 14983, 15700, 15723,
    15745, 15768, 15792, 15818, 15845, 15874, 15904, 15937, 15971, 16007, 16724, 16747, 16769,
    16792, 16816, 16842, 16869, 16898, 16928, 16961, 16995, 17031, 17748, 17771, 17793, 17816,
    17840, 17866, 17893, 17922, 17952, 17985, 18019, 18055, 18772, 18795, 18817, 18840, 18864,
    18890, 18917, 18946, 18976, 19009, 19043, 19079, 19796, 19819, 19841, 19864, 19888, 19914,
    19941, 19970, 20000, 20033, 20067, 20103, 20820, 20843, 20865, 20888, 20912, 20938, 20965,
    20994, 21024, 21057, 21091, 21127, 21844, 21867, 21889, 21912};

/* Byte offsets in INSTRUMENT_DATA.data[]. */
enum
{
  D00_INST_CARRIER_ATTACK           = 0,
  D00_INST_CARRIER_SUSTAIN_RELEASE  = 1,
  D00_INST_CARRIER_LEVEL            = 2,
  D00_INST_MODULATOR_ATTACK         = 3,
  D00_INST_CARRIER_WAVEFORM         = 4,
  D00_INST_MODULATOR_ATTACK_DECAY   = 5,
  D00_INST_MODULATOR_RELEASE        = 6,
  D00_INST_MODULATOR_LEVEL          = 7,
  D00_INST_MODULATOR_CHARACTERISTIC = 8,
  D00_INST_MODULATOR_WAVEFORM       = 9,
  D00_INST_FEEDBACK_CONNECTION      = 10
};

/* =========================================================
 * Data structures
 * ========================================================= */

// Structure representing the header of a D00 file
typedef struct
{
  char    id[D00_HEADER_ID_LENGTH]; /* "JCH\x26\x02\x66" for versions 2-4 */
  uint8_t type;

  uint8_t version;
  uint8_t speed;
  int8_t  subsongs;

  uint8_t soundcard;

  char songname[D00_NAME_LENGTH];
  char author[D00_NAME_LENGTH];
  char dummy[D00_NAME_LENGTH];

  uint16_t arrangement_data;
  uint16_t sequence_data;
  uint16_t instrument_data;
  uint16_t song_description;
  uint16_t spfx_data;
  uint16_t endmark;
} D00_HEADER;

// Structure representing the header of a D00 v1 file
typedef struct
{
  uint8_t version;
  uint8_t speed;
  int8_t  subsongs;

  uint16_t arrangement_data;
  uint16_t sequence_data;
  uint16_t instrument_data;
  uint16_t song_description;
  uint16_t lpulptr;
  uint16_t endmark;
} D00_HEADER_V1;

// Structure representing a single event in a D00 pattern
typedef struct
{
  bool      key, sequence_end;
  uint16_t *order_list, order_pos, pattern_pos;
  uint16_t  del, speed, rhcount, irhcount;
  uint16_t  freq, inst;
  uint16_t  spfx, ispfx;
  int16_t   transpose, slide, slideval, vibspeed;
  uint8_t vol, vibdepth, fxdel, modvol, cvol, levpuls, frameskip, nextnote, note, ilevpuls, trigger,
      fxflag;
} CHANNEL_DATA;

// Structure representing an instrument in a D00 file
typedef struct
{
  uint8_t data[11];
  uint8_t tunelev;
  uint8_t timer;
  uint8_t sr;
  uint8_t dummy[2];
} INSTRUMENT_DATA;

// Structure representing a special effect in a D00 file
typedef struct
{
  uint16_t instnr;
  int8_t   halfnote;
  uint8_t  modlev;
  int8_t   modlevadd;
  uint8_t  duration;
  uint16_t ptr;
} SPFX_DATA;

// Structure representing a level pulse in a D00 file
typedef struct
{
  uint8_t level;
  int8_t  voladd;
  uint8_t duration;
  uint8_t ptr;
} LEVEL_PULSE_DATA;

// Structure representing the arrangement of a D00 file
typedef struct
{
  uint16_t ptr[NR_OF_CHANNELS];
  uint8_t  volume[NR_OF_CHANNELS];
  uint8_t  dummy[5]; /* Reserved bytes in the on-disk arrangement. */
} ARRANGEMENT;

/* =========================================================
 * Player Globals
 * ========================================================= */

static uint8_t g_opl_register_values[256];
static uint8_t g_opl_register_valid[32];

static CHANNEL_DATA      g_channel_info[NR_OF_CHANNELS];
static INSTRUMENT_DATA  *g_inst;
static SPFX_DATA        *g_spfx;
static LEVEL_PULSE_DATA *g_level_pulse;

static D00_HEADER    *g_header;
static D00_HEADER_V1 *g_header_v1;

static uint8_t *g_song_data;
static uint8_t *g_song_description;

static uint16_t *g_sequence_data;

static uint8_t g_version;
static uint8_t g_current_subsong;

static bool g_song_end;

/* =========================================================
 * Function declarations
 * ========================================================= */

void opl_write(const uint8_t reg, const uint8_t value);

void update_fx(void);

void handle_note_event(const uint8_t channel, CHANNEL_DATA *ch, uint8_t note, uint8_t count);
bool handle_fx_event(const uint8_t channel, CHANNEL_DATA *ch, uint8_t fx, uint16_t fxop);

void set_volume(const uint8_t channel, CHANNEL_DATA *ch);
void set_modvolume(const uint8_t channel, CHANNEL_DATA *ch);
void set_frequency(const uint8_t channel, CHANNEL_DATA *ch);
void set_instrument(const uint8_t channel, CHANNEL_DATA *ch);
void play_note(const uint8_t channel, CHANNEL_DATA *ch);

#endif /* _D00_H */