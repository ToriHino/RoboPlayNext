/*
 * MDX: MXDRV music format player implementation for RoboPlay
 */

#ifndef __MDX_H
#define __MDX_H

#include <stdbool.h>
#include <stdint.h>

/* =========================================================
 * Constants
 * ========================================================= */

#define MDX_MAX_CHANNELS 16 /* 8 FM + 1 PCM + 7 Mercury ADPCM */
#define MDX_FM_CHANNELS  8
#define MAX_SEGMENTS     8 /* 8 * 16KB = 128KB max file size */

#define PDX_NUM_SAMPLES 96
#define OPL_WAVE_MEMORY 0x200000

#define MDX_TITLE_END_0 0x0D
#define MDX_TITLE_END_1 0x0A
#define MDX_TITLE_END_2 0x1A

/* Pitch fixed point: semitone index in bits [14:8], fraction in [7:0].
 * Matches the reference's "(5 + (note<<6) + detune) << 8" scale, where
 * note<<6 (i.e. *64) is itself already 1/64-semitone-per-detune-unit
 * pre-multiplied; the final <<8 here additionally gives headroom for
 * portamento accumulation at finer-than-OPM-KF resolution. */
#define PITCH_NOTE_BIAS 5

/* =========================================================
 * OPM register addresses
 * ========================================================= */

#define OPM_NOISE     0x0F
#define OPM_KEYON     0x08
#define OPM_LFRQ      0x18
#define OPM_PMD_AMD   0x19
#define OPM_CT_W      0x1B
#define OPM_RL_FB_CON 0x20
#define OPM_KC        0x28
#define OPM_KF        0x30
#define OPM_PMS_AMS   0x38
#define OPM_DT1_MUL   0x40
#define OPM_TL        0x60
#define OPM_KS_AR     0x80
#define OPM_AME_D1R   0xA0
#define OPM_DT2_D2R   0xC0
#define OPM_D1L_RR    0xE0

#define PDX_OCT 0x0Fu /* raw nibble for signed octave -1 (-1 & 0xF) */
#define PDX_FN  425u

/* Fixed register 0x38 value: PDX_OCT/PDX_FN never change between
 * notes (every PDX sample plays at the same derived rate) */
#define PDX_REG_0x38 ((uint8_t) ((PDX_OCT << 4) | ((PDX_FN >> 7) & 0x07u)))

#define NOTE_TABLE_SIZE 192u

static const uint8_t g_note_to_kc[NOTE_TABLE_SIZE] = {
    /* octave 0 */ 0x00,
    0x01,
    0x02,
    0x04,
    0x05,
    0x06,
    0x08,
    0x09,
    0x0A,
    0x0C,
    0x0D,
    0x0E,
    /* octave 1 */ 0x10,
    0x11,
    0x12,
    0x14,
    0x15,
    0x16,
    0x18,
    0x19,
    0x1A,
    0x1C,
    0x1D,
    0x1E,
    /* octave 2 */ 0x20,
    0x21,
    0x22,
    0x24,
    0x25,
    0x26,
    0x28,
    0x29,
    0x2A,
    0x2C,
    0x2D,
    0x2E,
    /* octave 3 */ 0x30,
    0x31,
    0x32,
    0x34,
    0x35,
    0x36,
    0x38,
    0x39,
    0x3A,
    0x3C,
    0x3D,
    0x3E,
    /* octave 4 */ 0x40,
    0x41,
    0x42,
    0x44,
    0x45,
    0x46,
    0x48,
    0x49,
    0x4A,
    0x4C,
    0x4D,
    0x4E,
    /* octave 5 */ 0x50,
    0x51,
    0x52,
    0x54,
    0x55,
    0x56,
    0x58,
    0x59,
    0x5A,
    0x5C,
    0x5D,
    0x5E,
    /* octave 6 */ 0x60,
    0x61,
    0x62,
    0x64,
    0x65,
    0x66,
    0x68,
    0x69,
    0x6A,
    0x6C,
    0x6D,
    0x6E,
    /* octave 7 */ 0x70,
    0x71,
    0x72,
    0x74,
    0x75,
    0x76,
    0x78,
    0x79,
    0x7A,
    0x7C,
    0x7D,
    0x7E,
    /* octave 8  (clamped beyond here in practice; kept for headroom) */
    0x70,
    0x71,
    0x72,
    0x74,
    0x75,
    0x76,
    0x78,
    0x79,
    0x7A,
    0x7C,
    0x7D,
    0x7E,
    /* octave 9 */
    0x70,
    0x71,
    0x72,
    0x74,
    0x75,
    0x76,
    0x78,
    0x79,
    0x7A,
    0x7C,
    0x7D,
    0x7E,
    /* octave 10 */
    0x70,
    0x71,
    0x72,
    0x74,
    0x75,
    0x76,
    0x78,
    0x79,
    0x7A,
    0x7C,
    0x7D,
    0x7E,
    /* octave 11 */
    0x70,
    0x71,
    0x72,
    0x74,
    0x75,
    0x76,
    0x78,
    0x79,
    0x7A,
    0x7C,
    0x7D,
    0x7E,
    /* octave 12 */
    0x70,
    0x71,
    0x72,
    0x74,
    0x75,
    0x76,
    0x78,
    0x79,
    0x7A,
    0x7C,
    0x7D,
    0x7E,
    /* octave 13 */
    0x70,
    0x71,
    0x72,
    0x74,
    0x75,
    0x76,
    0x78,
    0x79,
    0x7A,
    0x7C,
    0x7D,
    0x7E,
    /* octave 14 */
    0x70,
    0x71,
    0x72,
    0x74,
    0x75,
    0x76,
    0x78,
    0x79,
    0x7A,
    0x7C,
    0x7D,
    0x7E,
    /* octave 15 */
    0x70,
    0x71,
    0x72,
    0x74,
    0x75,
    0x76,
    0x78,
    0x79,
    0x7A,
    0x7C,
    0x7D,
    0x7E,
};

/* Carrier operator bitmask per CON algorithm (0-7).
 * Bit i corresponds to OPM operator i (stride-8 order), matching
 * the con_masks[] table in fm_opm_driver_set_tl(). */
static const uint8_t g_carrier_mask[8] = {
    0x08, 0x08, 0x08, 0x08, /* CON 0-3: op3 only */
    0x0C,                   /* CON 4:   op2+op3 */
    0x0E, 0x0E,             /* CON 5-6: op1+op2+op3 */
    0x0F,                   /* CON 7:   all */
};

/* MDX MML volume (0-15) to OPM TL attenuation lookup, plus an extended
 * 128+ range treated as a direct TL value (vol - 128). Matches
 * mdx_volume_to_opm() in the reference driver exactly. */
static const uint8_t g_volume_to_tl[16] = {
    0x2A, 0x28, 0x25, 0x22, 0x20, 0x1D, 0x1A, 0x18, 0x15, 0x12, 0x10, 0x0D, 0x0A, 0x08, 0x05, 0x02,
};

/* =========================================================
 * ADPCM decoder
 * ========================================================= */

/* Dialogic/Oki step-size table */
static const int16_t g_step_size[49] = {
    16,  17,  19,  21,  23,  25,  28,  31,  34,  37,  41,   45,   50,   55,   60,  66,  73,
    80,  88,  97,  107, 118, 130, 143, 157, 173, 190, 209,  230,  253,  279,  307, 337, 371,
    408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552};

static const int8_t g_step_adjust[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

#define DECODE_NIBBLE(c, out)                                                                      \
  do                                                                                               \
  {                                                                                                \
    uint16_t ix = ((uint16_t) si << 3) | ((c) & 7u);                                               \
    int16_t  e  = g_adpcm_diff[ix];                                                                \
    if ((c) & 8u)                                                                                  \
      last -= e;                                                                                   \
    else                                                                                           \
      last += e;                                                                                   \
    if (last > 2047) last = 2047;                                                                  \
    if (last < -2048) last = -2048;                                                                \
    si    = g_adpcm_next[ix];                                                                      \
    (out) = (uint16_t) last & 0x0FFFu;                                                             \
  } while (0)

#define PDX_DECODE_CHUNK 512u

/* =========================================================
 * Data structures
 * ========================================================= */

typedef struct
{
  int16_t last;
  int16_t step_index;
} ADPCM_STATUS;

typedef struct
{
  uint8_t  enable;
  uint8_t  waveform; /* 0=sawtooth, 1=square, 2=triangle */
  uint16_t period;
  int16_t  amplitude;
  uint16_t phase;
  int16_t  pitch; /* current LFO output value */
} MDX_LFO;

typedef struct
{
  uint8_t  seg;
  uint16_t ofs;
} MDX_PTR;

/* =========================================================
 * Per-channel playback state
 * ========================================================= */

typedef struct
{
  MDX_PTR pc;
  int32_t pitch; /* fixed point, see PITCH_NOTE_BIAS comment */
  int16_t detune;
  int16_t portamento;
  int16_t ticks_remaining;
  int16_t staccato_counter;
  uint8_t staccato; /* MML q# value, default 8 */
  uint8_t key_on_delay;
  uint8_t key_on_delay_counter;
  uint8_t volume;     /* MML 0-15, or extended 128+ */
  uint8_t opm_volume; /* cached volume_to_tl(volume) */
  uint8_t pan;
  int8_t  voice_num; /* -1 = none selected yet */
  int8_t  note;      /* -1 = no note currently held */
  uint8_t skip_note_off;
  uint8_t skip_note_on;
  uint8_t slot_mask;
  uint8_t con;
  uint8_t fl_con_reg;
  uint8_t tl[4]; /* base TL values from the loaded voice */
  MDX_LFO pitch_lfo;
  MDX_LFO amplitude_lfo;
  uint8_t lfo_delay;
  uint8_t lfo_delay_counter;
  uint8_t mhon; /* OPM hardware LFO enabled for channel */
  uint8_t keysync;
  uint8_t pms_ams;
  uint8_t waiting; /* parked at sync-wait (0xEE) */
  uint8_t ended;
  uint8_t used;
  uint8_t effects_active;
} MDX_CHANNEL;

/* =========================================================
 * Player globals
 * ========================================================= */

static uint8_t g_segment_list[MAX_SEGMENTS];
static uint8_t g_num_segments;
static uint8_t g_current_segment;

static MDX_PTR  g_voice_pc;   /* base position of voice table */
static uint8_t  g_num_voices; /* number of 27-byte entries in table */
static uint32_t g_file_size;  /* total bytes loaded across all segments */

static uint8_t     g_num_channels;
static MDX_CHANNEL g_ch[MDX_MAX_CHANNELS];
static uint8_t     g_ended; /* 1 once every used channel has ended */

/* Timing: get_refresh() returns the live MXDRV tick rate, derived from
 * the Timer B byte set by the MDX tempo command (0xFF), using the real
 * X68000 OPM Timer B hardware formula:
 *   rate_hz = 4000000 / (1024 * (256 - timer_b))
 */
static uint8_t g_timer_b;

static char *g_title_str;
static char *g_pdx_filename; /* points into loaded MDX data, segment 0 */
static char  g_empty_str[1];

static uint16_t g_pdx_header_slot[PDX_NUM_SAMPLES];
static bool     g_pdx_loaded;

/* =========================================================
 * Function declarations
 * ========================================================= */

static bool load_file_data(void);
static bool parse_header(void);
static void ensure_pdx_extension(char *filename);
bool        pdx_load(const char *pdx_file_name);
static void channels_init(void);
static void channel_tick(uint8_t ci);

#endif /* __MDX_H */