/*
 * MuSICA / BGM player implementation for RoboPlay
 */

#ifndef __BGM_H
#define __BGM_H

#include <stdint.h>
#include <stdbool.h>

/* =========================================================
 * Constants
 * ========================================================= */

#define MUSICA_MAX_CHANNELS   17
#define MUSICA_HEADER_SIZE    35          /* 1 + 17*2 */

/* A .BGM written by MuSICA is a BASIC BSAVE file: FEh, start, end, exec */
#define BSAVE_MAGIC           0xFE
#define BSAVE_HEADER_SIZE     7
#define MUSICA_DEFAULT_BASE   0xA5B7      /* MuSICA's default export address (the manual's BASIC example uses A600) */
#define MUSICA_ALT_BASE       0xA600

/* Channel mapping (0-based internally) */
#define CH_OPLL_START   0
#define CH_OPLL_END     8
#define CH_PSG_START    9
#define CH_PSG_END      11
#define CH_SCC_START    12
#define CH_SCC_END      16
#define CH_RHYTHM       6                 /* only when header mode == 0 */

#define BGM_DETUNE_SCALE    1
#define BGM_VIBRATO_SCALE   1
#define BGM_PORTA_SCALE     16

/* Number of argument bytes of the two commands the spec calls "unused", the spec does not say */
#define BGM_CMD82_ARGS  0
#define BGM_CMD8A_ARGS  1

/* Software envelope phases (PSG / SCC) */
#define ENV_IDLE     0
#define ENV_ATTACK   1
#define ENV_DECAY    2
#define ENV_SUSTAIN  3
#define ENV_RELEASE  4

#define PITCH_MAX  (95 * 256 - 1)

/* =========================================================
 * Tables
 * ========================================================= */

static const uint16_t opll_fnum12[12] =
{
  345, 365, 387, 410, 435, 460, 488, 517, 547, 580, 615, 651
};

/* PSG period = 111861 / f.  O1C = 32.7 Hz.  SCC uses period-1. */
static const uint16_t psg_period[96] =
{
  0x0D5D,0x0C9C,0x0BE7,0x0B3C,0x0A9B,0x0A02,0x0973,0x08EB,0x086B,0x07F2,0x0780,0x0714,
  0x06AE,0x064E,0x05F4,0x059E,0x054D,0x0501,0x04B9,0x0475,0x0435,0x03F9,0x03C0,0x038A,
  0x0357,0x0327,0x02FA,0x02CF,0x02A6,0x0280,0x025D,0x023B,0x021B,0x01FC,0x01E0,0x01C5,
  0x01AC,0x0193,0x017D,0x0167,0x0153,0x0140,0x012E,0x011D,0x010D,0x00FE,0x00F0,0x00E2,
  0x00D6,0x00CA,0x00BE,0x00B4,0x00AA,0x00A0,0x0097,0x008F,0x0087,0x007F,0x0078,0x0071,
  0x006B,0x0065,0x005F,0x005A,0x0055,0x0050,0x004C,0x0047,0x0043,0x0040,0x003C,0x0039,
  0x0035,0x0032,0x0030,0x002D,0x002A,0x0028,0x0026,0x0024,0x0022,0x0020,0x001E,0x001C,
  0x001B,0x0019,0x0018,0x0016,0x0015,0x0014,0x0013,0x0012,0x0011,0x0010,0x000F,0x000E
};

static const uint8_t default_scc_wave[32] =
{
  0x80,0x80,0x80,0x80,0x80,0x80,0x80,0x80,
  0x80,0x80,0x80,0x80,0x80,0x80,0x80,0x80,
  0x7F,0x7F,0x7F,0x7F,0x7F,0x7F,0x7F,0x7F,
  0x7F,0x7F,0x7F,0x7F,0x7F,0x7F,0x7F,0x7F
};

/* Vibrato: triangle of VIB_STEPS LFO ticks per cycle, peak = +/- depth.
   Table values are in thirds of the peak. */
#define VIB_STEPS 4
static const int8_t vib_tri[VIB_STEPS] = { 0, 3, 0, -3 };

/* =========================================================
 * Data structures
 * ========================================================= */

typedef struct
{
  uint8_t  mode;                        /* 0 = 6 melody + rhythm, 1 = 9 melody */
  uint16_t seq_ptr[MUSICA_MAX_CHANNELS];/* absolute addresses, 0 = unused */
} MUSICA_HEADER;

typedef struct
{
  /* sequencer */
  bool     active;
  uint16_t seq_pos;                     /* offset of next sequence-list entry */
  uint16_t block_start;                 /* offset of the block being played   */
  uint16_t pos;                         /* offset of next command in block    */
  uint8_t  repeats_left;
  uint16_t note_length;                 /* ticks left of current note / wait  */
  uint16_t gate;                        /* ticks until key-off (0 = none)     */

  /* state set by commands */
  uint8_t  volume;                      /* 0..15 exactly as 60h..6Fh          */
  uint8_t  timbre;                      /* FM: 0 = user, 1..15 = presets      */
  uint8_t  q;                           /* 0..8                               */
  bool     legato;
  bool     sustain;
  uint8_t  detune;                      /* 87h: raises pitch by N/256 semitone   */
  uint16_t utim_abs;                    /* FM: address of the 83h user timbre (0 = none) */
  uint8_t  porta;                       /* 88h: glide step per LFO tick, 0 = off  */
  uint8_t  vibrato;                     /* 89h: depth, 0 = off                   */
  uint8_t  lfo_speed;                   /* 8Bh: game ticks per LFO tick (>= 1)   */

  /* pitch, in 1/256 semitone: base_idx * 256 + lfo_off + detune */
  uint8_t  base_idx;                    /* note index 0..94 (01h = 0)            */
  bool     has_prev;                    /* a previous pitch exists (for portamento) */
  int16_t  lfo_off;                     /* vibrato offset or remaining glide distance */
  uint8_t  lfo_cnt;
  uint8_t  vib_phase;

  /* sounding state */
  bool     key_on;
  uint8_t  reg20;                       /* OPLL shadow of 0x20+ch */

  /* PSG / SCC timbre + software envelope */
  uint8_t  tim_at, tim_dt, tim_sl, tim_rt;
  uint8_t  tim_nf, tim_tn;              /* PSG only */
  uint8_t  env_phase;
  uint8_t  env_level;                   /* 0..15 */
  uint8_t  env_cnt;
  uint8_t  out_cache;                   /* last volume written (0xFF = none) */
} MUSICA_CH;

/* =========================================================
 * Player Globals
 * ========================================================= */

static MUSICA_HEADER g_header;
static MUSICA_CH     g_ch[MUSICA_MAX_CHANNELS];

static uint8_t   g_segment;
static uint16_t  g_song_size;
static uint16_t  g_base_addr;          /* address the file was compiled for */
static bool      g_legacy;             /* older layout: pointers go straight to the command streams */

static bool      g_use_opll, g_use_psg, g_use_scc;
static uint8_t   g_psg_mixer;          /* shadow of PSG reg 7 */
static uint8_t   g_rhythm_vol[3];      /* shadow of OPLL regs 36h..38h */
static uint8_t   g_wave_tmp[32];

/* =========================================================
 * Function declarations
 * ========================================================= */

static uint16_t read16(const uint8_t *p);
static bool rel(uint16_t abs_addr, uint16_t *off);
static uint16_t guess_base(void);
static bool read_legacy_header(uint16_t base);

static void silence_all(void);

static bool next_block(MUSICA_CH *c);
static void process_channel(uint8_t ch);

#endif /* __BGM_H */