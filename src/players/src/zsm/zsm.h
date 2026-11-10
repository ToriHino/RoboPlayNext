/*
 * ZSM: Commander X16 zsound player
 *
 * VERA PSG (16 voices) is emulated on the OPL4 FM section, the YM2151 stream goes to the OPM.
 */

#ifndef __ZSM_H
#define __ZSM_H

/* =========================================================
 * Constants
 * ========================================================= */

#define NR_OF_PSG_CHANNELS 16

/* The song data is kept in mapper segments; the list holds at most this many. */
#define ZSM_MAX_SEGMENTS   256

#define ZSM_END_OF_DATA    0x80

/* How many extra times the loop section is played before update() reports the
   end of the song. 0 ignores the loop point (old behaviour: end of data = end
   of song, the framework restarts from the beginning). */
#ifndef ZSM_LOOP_COUNT
#define ZSM_LOOP_COUNT     1
#endif

#define WAVEFORM_PULSE     0x00
#define WAVEFORM_SAWTOOTH  0x40
#define WAVEFORM_TRIANGLE  0x80
#define WAVEFORM_NOISE     0xC0
#define WAVEFORM_NONE      0xFF   /* OPL channel not set up yet */

#define NOISE_FV_DEFAULT 3333
#define NOISE_FV_MIN     1000
#define NOISE_FV_MAX     8000

/* VERA frequency word -> OPL4 FM fnum:
     f_vera = fv * 48828.125 / 2^17            (VERA PSG rate = 25 MHz / 512, / 2^17)
     fnum   = f * 2^(20 - block) / R            (R = OPL4 FM sample rate, MULT = 1)
            = fv * 7.88891 / 2^block
   The OPL4 FM section runs at 33868800 / 684 = 49515.8 Hz, which is 0.4 % (7 cents) lower
   than the 49716 Hz of a real OPL3 - not 44100 Hz, which is the rate of the wave table part.
   FNUM_BASE is 7.88891 * 2^12. The highest note reachable (block 7, fnum 1023)
   is about 6.2 kHz (fv ~ 16600); higher values are clamped. */

#define FNUM_BASE 32313L

/* Highest fv for which the fnum still fits in 10 bits, per block 0..6.
   Choosing the lowest fitting block keeps fnum as large (precise) as possible.
   (Untuned: 129, 259, 518, 1037, 2075, 4151, 8303) */
#define BLOCK_LIMIT(b) ((uint16_t)(((2047UL << (11 + (b))) - 1UL) / (unsigned long)FNUM_BASE))

static const uint16_t g_block_limit[7] =
{
  BLOCK_LIMIT(0), BLOCK_LIMIT(1), BLOCK_LIMIT(2), BLOCK_LIMIT(3),
  BLOCK_LIMIT(4), BLOCK_LIMIT(5), BLOCK_LIMIT(6)
};

/* Operator register offset of the modulator within an FM bank (carrier = +3).
   VERA voices 0..8 are OPL4 FM channels 0..8 (bank 1), voices 9..15 are
   channels 0..6 of bank 2. */
static const uint8_t g_op_offset[NR_OF_PSG_CHANNELS] =
{
  0x00, 0x01, 0x02, 0x08, 0x09, 0x0a, 0x10, 0x11, 0x12,
  0x00, 0x01, 0x02, 0x08, 0x09, 0x0a, 0x10
};

/* Channel number within the bank (for registers 0xA0 / 0xB0 / 0xC0) */
static const uint8_t g_chan_index[NR_OF_PSG_CHANNELS] =
{
  0, 1, 2, 3, 4, 5, 6, 7, 8,
  0, 1, 2, 3, 4, 5, 6
};

/* VERA volume (0..63) -> OPL TL (0.75 dB per step).
   Derived from the VERA PSG volume curve as implemented in the X16 emulator
   (vera_psg.c volume_lut, 0..511): TL = round(20 * log10(511 / lut[v]) / 0.75),
   clamped to 63. Volume 0 is handled by keying the channel off. */
static const uint8_t g_vol_to_tl[64] =
{
  63, 56, 48, 43, 40, 39, 39, 38, 37, 36, 36, 35, 34, 34, 33, 32,
  32, 31, 30, 30, 29, 28, 28, 27, 26, 26, 25, 24, 24, 23, 22, 21,
  21, 20, 19, 19, 18, 17, 17, 16, 15, 15, 14, 13, 13, 12, 11, 11,
  10,  9,  9,  8,  7,  7,  6,  5,  5,  4,  3,  3,  2,  1,  1,  0
};

/* Extra attenuation (in TL steps) per waveform, indexed by WAVEFORM_x >> 6.
   All VERA waveforms have the same peak level, but the FM approximations do
   not have the same loudness. Tune by ear; positive = quieter. */
static const uint8_t g_wave_bias[4] =
{
  0, 0, 0, 0
};

/* Pulse width (0..63) -> modulator TL.
   VERA's duty cycle is (width + 1) / 128, so 0..50 %. The pulse is made by a
   half-sine modulator (waveform 1) that phase-modulates a square carrier
   (waveform 6); the modulator TL sets how much the falling edge is delayed.
   Measured on the OPL3 core (Nuked): TL 38..63 give a plain 50 % square, TL 20..37
   give a clean 10..38 % pulse in 0.75 dB steps, below that the result is distorted.
   The table maps each width to the TL whose measured duty is closest, so the
   64 widths share about 20 distinct settings. */
static const uint8_t g_pulse_width_tl[64] =
{
  10, 10, 10, 10, 10, 10, 10, 12, 12, 12, 20, 20, 21, 22, 22, 23,
  24, 25, 26, 26, 27, 27, 28, 28, 29, 29, 30, 30, 31, 31, 32, 32,
  32, 33, 33, 33, 34, 34, 34, 34, 35, 35, 35, 35, 35, 36, 36, 36,
  36, 36, 36, 36, 36, 36, 36, 36, 37, 37, 37, 37, 37, 37, 37, 37
};

/* Operator settings per waveform. Level (TL) registers are written separately. */
typedef struct
{
  uint8_t mod_20, mod_60, mod_80, mod_e0;
  uint8_t car_20, car_60, car_80, car_e0;
  uint8_t fb_conn;
} WAVE_PATCH;

static const WAVE_PATCH g_patch[4] =
{
  /* pulse    */ { 0x21, 0xf0, 0x0e, 0x01,   0x21, 0xf0, 0x0e, 0x06,   0x00 },
  /* sawtooth */ { 0x21, 0xfe, 0x0e, 0x00,   0x21, 0xfe, 0x0e, 0x07,   0x09 },
  /* triangle */ { 0x21, 0xf0, 0x0e, 0x04,   0x21, 0xf0, 0x0e, 0x00,   0x07 },
  /* noise    */ { 0xe5, 0xf0, 0x0e, 0x02,   0x21, 0xf0, 0x0e, 0x02,   0x0e }
};

/* =========================================================
 * Data structures
 * ========================================================= */

typedef struct
{
  uint8_t  magic_header[2];
  uint8_t  version;
  uint8_t  loop_point[3];
  uint8_t  pcm_offset[3];
  uint8_t  fm_channel_mask;
  uint16_t psg_channel_mask;
  uint16_t tick_rate;
  uint16_t reserved;
} ZSM_HEADER;

/* Shadow of the VERA voice registers */
typedef struct
{
  uint8_t freq_low;
  uint8_t freq_high;
  uint8_t pan_volume;
  uint8_t wave_pulse_width;
} ZSM_PSG_REGISTERS;

typedef enum
{
  FREQUENCY_LOW,
  FREQUENCY_HIGH,
  PAN_VOLUME,
  WAVE_PULSE_WIDTH
} ZSM_PSG_REGISTER_TYPE;

/* State of the OPL4 FM channel that emulates a VERA voice. The reg_* / *_tl
   members cache what was last written, so unchanged values are never sent. */
typedef struct
{
  uint8_t wave;         /* WAVEFORM_xxx loaded in the channel, or WAVEFORM_NONE */
  uint8_t pulse_width;  /* VERA pulse width, 0..63 */
  uint8_t volume;       /* VERA volume, 0..63 */
  uint8_t pan;          /* OPL4 CHA/CHB bits for register 0xC0 (0x10 = left, 0x20 = right) */
  uint8_t fb_conn;      /* feedback / connection bits for register 0xC0 */
  uint8_t fnum_low;     /* wanted register 0xA0 value */
  uint8_t blk_hi;       /* wanted register 0xB0 value without the key-on bit */
  uint8_t reg_a0;       /* last written 0xA0 */
  uint8_t reg_b0;       /* last written 0xB0 (includes key-on) */
  uint8_t mod_tl;       /* last written modulator TL (0xFF = unknown) */
  uint8_t car_tl;       /* last written carrier TL   (0xFF = unknown) */
} OPL_REGISTERS;

/* =========================================================
 * Player Globals
 * ========================================================= */

static ZSM_HEADER g_header;
static float      g_refresh;

/* Song data: header sits in front of segment 0 so file offsets map 1:1 onto
   (segment, offset) pairs. */
static uint8_t  g_segment_list[ZSM_MAX_SEGMENTS];
static uint8_t  g_segment_index;
static uint8_t  g_last_segment;
static uint8_t *g_data_end;       /* first unused byte in the last segment */

static uint8_t *g_song_data;
static uint8_t *g_song_limit;     /* end of valid data in the current segment */
static uint16_t g_delay_counter;

static bool     g_has_loop;
static uint8_t  g_loop_segment;
static uint16_t g_loop_offset;
static uint8_t  g_loops_done;

/* One bit per VERA voice */
static uint16_t g_freq_dirty;     /* pitch must be recomputed and written */
static uint16_t g_key_dirty;      /* only the key-on state may have changed */

static ZSM_PSG_REGISTERS g_psg_channels[NR_OF_PSG_CHANNELS];
static OPL_REGISTERS     g_opl_channels[NR_OF_PSG_CHANNELS];

/* =========================================================
 * Function declarations
 * ========================================================= */

uint8_t  get_next_data_byte(void);
void     seek_to(uint8_t segment_index, uint16_t offset);
void     psg_write(uint8_t data);
void     fm_write(uint8_t data);
void     ext_cmd(void);

void     opl_out(uint8_t channel, uint8_t reg, uint8_t value);
void     write_c0(uint8_t channel);
void     select_wave(uint8_t channel, uint8_t waveform);
void     update_level(uint8_t channel);
uint16_t vera_to_opl_freq(uint16_t fv);
void     update_frequency(uint8_t channel, bool recompute);
void     flush_channels(void);

#endif /* __ZSM_H */