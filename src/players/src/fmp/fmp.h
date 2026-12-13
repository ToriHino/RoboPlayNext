/*
 * FMP: FM Player (PLAY6 / FMC data: .OPI .OVI .OZI .FMD) player for RoboPlay
 */

#ifndef __FMP_H
#define __FMP_H

#include <stdint.h>
#include <stdbool.h>

/* =========================================================
 * Constants
 * ========================================================= */

#define FMP_FM_PARTS   6
#define FMP_SSG_PARTS  3
#define FMP_PARTS      (FMP_FM_PARTS + FMP_SSG_PARTS)
#define FMP_DEFAULT_TB 0xCA
#define FMP_MAX_STEPS  2048     /* commands per part per tick, loop-without-notes guard */

static const uint16_t fm_freq_table[12] =
{
  0x026A, 0x028F, 0x02B6, 0x02DF, 0x030B, 0x0339,
  0x036A, 0x039E, 0x03D5, 0x0410, 0x044E, 0x048F
};

static const uint16_t ssg_freq_table[12] =
{
  0x0EE8, 0x0E12, 0x0D48, 0x0C89, 0x0BD5, 0x0B2B,
  0x0A8A, 0x09F3, 0x0964, 0x08DD, 0x085E, 0x07E6
};

/* Carriers per algorithm (bit s = operator at register offset 4*s) */
static const uint8_t alg_vol_table[8] = { 0x8, 0x8, 0x8, 0x8, 0xC, 0xE, 0xE, 0xF };

static const uint8_t vol_table[16] =
{
  64, 59, 56, 52, 48, 42, 40, 37, 34, 32, 29, 26, 24, 21, 18, 16
};

/* ((volume - 1) << 8) / volume for volume 1-16 */
static const uint8_t ssg_vol_table[16] =
{
  0, 128, 170, 192, 204, 213, 219, 224, 227, 230, 232, 234, 236, 237, 238, 240
};

/* =========================================================
 * Data structures
 * ========================================================= */

/* Pitch LFO (P, Q, R) */
typedef struct
{
  uint8_t  delay, speed, delay_cnt, speed_cnt, depth, depth_cnt, waveform;
  int16_t  rate, rate2;
} FMP_LFO;

/* Volume LFO (A / E) */
typedef struct
{
  uint8_t  delay, speed, delay_cnt, speed_cnt, depth, depth_cnt, rate, rate_orig;
} FMP_ALFO;

/* Operator level LFO (W) */
typedef struct
{
  uint8_t  delay, speed, delay_cnt, speed_cnt, depth, depth_cnt, rate, rate_orig, rate_curr, sync;
} FMP_WLFO;

typedef struct
{
  uint16_t ptr;                   /* file position of next byte, 0 = ended */
  uint16_t loop_ptr;              /* 0 = none */
  int16_t  detune;
  uint16_t actual_freq;
  uint16_t prev_freq;
  uint8_t  sync;                  /* 0, 1 playing, 2 waiting for S */
  uint8_t  default_len;
  uint8_t  current_vol;
  uint8_t  actual_vol;
  uint8_t  gate_cmp;
  uint8_t  gate_cnt;
  uint8_t  tonelen_cnt;
  uint8_t  keyon_delay;
  uint8_t  keyon_delay_cnt;
  uint8_t  prev_note;
  uint8_t  note_diff;             /* transpose */
  bool     tie;
  bool     slur;
  bool     tie_cont;
  bool     rest;
  bool     keyon;
  bool     lfo_sync;              /* a new note: frequency and LFOs are initialised */
  bool     off;
  bool     ssg;
  bool     rhythm;
  uint8_t  out;                   /* keyon register value: FM 0-2 / 4-6, SSG 0-2 */

  /* Pitch bend */
  bool     pitchbend;
  uint8_t  pit_target_note;
  uint16_t pit_target_freq;
  uint8_t  pit_delay, pit_speed, pit_speed_cnt, pit_rate;

  /* LFO */
  bool     f_p, f_q, f_r, f_w, f_a, f_e, f_lfo;
  FMP_LFO  lfo[3];

  /* FM */
  uint8_t  tone_tl[4];
  uint8_t  slot_rel_vol[4];
  uint8_t  slot_vol_mask;         /* carriers */
  uint8_t  pan;                   /* B4: pan, AMS, PMS */
  FMP_ALFO alfo;
  FMP_WLFO wlfo;
  uint8_t  hlfo_delay, hlfo_freq, hlfo_apms, hlfo_delay_cnt;

  /* SSG */
  uint8_t  env[6];                /* start, attack, decay, sustain level, sustain rate, release */
  uint8_t  envbak[6];
  uint8_t  vol;                   /* target level, 0-255 */
  uint8_t  octave;
  uint8_t  curr_vol;
  bool     f_attack, f_decay, f_sustain, f_release, f_portamento;
} FMP_PART;

FMP_PART       g_parts[FMP_PARTS];
FMP_PART       g_rhythm;                  /* the rhythm part */
uint8_t        g_rh_mask;
uint8_t        g_rh_tl;
uint8_t        g_rh_vol[8];
uint8_t        g_rh_pan[8];
uint16_t       g_size;
uint16_t       g_part_ptr[FMP_PARTS];     /* FM 1-6, SSG 1-3 */
uint16_t       g_loop_ptr[FMP_PARTS];
uint16_t       g_rhythm_ptr;
uint16_t       g_rhythm_loop;
uint16_t       g_fm_tone_ptr;
uint16_t       g_ssg_tone_ptr;
uint8_t        g_bar;
uint8_t        g_data_version;
bool           g_flag_q;
bool           g_flag_octave_fix;
uint8_t        g_segment_list[256];
uint8_t        g_segment_count;
uint8_t        g_current;
uint8_t        g_timer_b;
uint8_t        g_ssg_mix;
uint8_t        g_fm_vol;
uint8_t        g_rand71;

/* =========================================================
 * Function declarations
 * ========================================================= */

static uint8_t read_byte(const uint16_t pos);
static void write_byte(const uint16_t pos, const uint8_t value);
static uint16_t read_word(const uint16_t pos);
static void read_table(const uint16_t first, const uint8_t count, uint16_t *dest);

static void fm_write(const FMP_PART *p, const uint8_t reg, const uint8_t value);
static void fm_key(const FMP_PART *p, const bool on);

static void ssg_vol(FMP_PART *p);
static void rhythm_pan_vol(const uint8_t i);

static void part_cmd(FMP_PART *p);
static void part_ssg(FMP_PART *p);
static void part_fm(FMP_PART *p);
static void part_rhythm(FMP_PART *p);

#endif /* __FMP_H */