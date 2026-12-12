/*
 * PMD: Professional Music Driver (.M) player for RoboPlay - FM, SSG and Rhythm
 *
 */
#ifndef __PMD_H
#define __PMD_H
 
#include <stdint.h>
#include <stdbool.h>
 
/* =========================================================
 * Constants
 * ========================================================= */

#define PMD_FM_PARTS      6
#define PMD_SSG_PARTS     3
#define PMD_RHYTHM_PARTS  1
#define PMD_PARTS         (PMD_FM_PARTS + PMD_SSG_PARTS + PMD_RHYTHM_PARTS)
#define PMD_RHYTHM_INDEX  (PMD_FM_PARTS + PMD_SSG_PARTS)   /* index 9 */
#define PMD_HEADER_WORDS  12      /* 11 parts + rhythm table */
#define PMD_TONE_SIZE     26      /* number + 24 operator bytes + alg/fb */
#define PMD_DEFAULT_TB    200
#define PMD_MAX_STEPS     2048    /* commands per part per tick, loop-without-notes guard */
#define PMD_RHYTHM_STACK  1       /* nested rhythm subroutine depth */
 
#define OPNA_WRITE(bank, reg, val) g_player_interface->write_opna_register((bank), (reg), (val))

/* F-numbers C..B */
static const uint16_t fnum[12] =
{
  0x026A, 0x028F, 0x02B6, 0x02DF, 0x030B, 0x0339,
  0x036A, 0x039E, 0x03D5, 0x0410, 0x044E, 0x048F
};

/* SSG periods C..B at octave 0, shifted right by the octave */
static const uint16_t psg_tune[12] =
{
  0x0EE8, 0x0E12, 0x0D48, 0x0C89, 0x0BD5, 0x0B2B,
  0x0A8A, 0x09F3, 0x0964, 0x08DD, 0x085E, 0x07E6
};

/* Carrier operators per algorithm, in register order (bit k = reg 40+4k) */
static const uint8_t carrier_mask[8] = { 8, 8, 8, 8, 12, 14, 14, 15 };

/* Parameter bytes of the commands that are skipped, index = 0xFF - command.
 * Commands with their own code in step_part() have 0xFF in the table. */
#define H 0xFF
static const uint8_t param_len[0x4F] =
{
/* FF */ H, H, H, H, H, H, H, H,  H, H, H, H, H, 4, 1, H,
/* EF */ H, H, H, H, 1, 1, 1, 1,  H, 1, 2, 1, H, H, H, H,
/* DF */ 1, H, H, 1, 1, H, 1, 1,  1, 2, H, 1, 1, 1, 1, H,
/* CF */ 1, 6, H, H, 1, 1, 1, 3,  3, 6, 1, H, 2, 1, 0, H,
/* BF */ 4, 1, 2, 1, 1, 1, 1, 2,  1, 1, 2, 16, 1, H, 1
};
#undef H

/* =========================================================
 * Data structures
 * ========================================================= */

typedef struct
{
  uint16_t ptr;                   /* file position of next byte, 0 = ended */
  uint16_t loop;                  /* set by command 0xF6 (L), 0 = none */
  int16_t  detune;
  uint8_t  leng;                  /* ticks left of the current note */
  uint8_t  qdata;                 /* gate time (q) */
  uint8_t  qdatb;                 /* gate time (Q) */
  uint8_t  qdat;                  /* gate time for the current note */
  uint8_t  volume;                /* 0-127 (FM) / 0-15 (SSG) */
  uint8_t  volpush;               /* one-note volume + 1, 0 = none */
  uint8_t  onkai;                 /* current note, 0xFF = rest */
  uint8_t  keyoff_done;           /* non-zero: no gate key-off pending */
  int8_t   shift;                 /* transpose */
  int8_t   shift_def;
  uint8_t  pan;                   /* B4 bits 7-6 */
  uint8_t  alg;
  uint8_t  tl[4];                 /* tone TL in register order 40/44/48/4C */
  uint8_t  carrier;               /* bit k set: operator k (reg 40+4k) is a carrier */
  uint8_t  bank;
  uint8_t  ch;
  bool     ssg;
  bool     rhythm;                /* true for the OPNA rhythm part */
  bool     done;                  /* SSG: part ended, envelope still releasing */
  uint8_t  vp_flag;               /* one-note volume was just set */
  uint8_t  onkai_def;             /* last note, for the 0xC note */
  /* SSG */
  uint8_t  psgpat;                /* mixer pattern: tone/noise */
  uint8_t  extend;                /* bit 0: extended detune */
  int8_t   envf;                  /* 0 attack, 1 decay, 2 release, 3 unused, -1 extended envelope */
  int8_t   penv;
  uint8_t  pat, patb, pv2, pr1, pr1b, pr2, pr2b;
  uint8_t  e_ar, e_dr, e_sr, e_rr, e_sl, e_al;   /* extended envelope */
  uint8_t  e_count, e_vol;
  int8_t   e_arc, e_drc, e_src, e_rrc;
} PMD_PART;
 
/* Global rhythm state (single rhythm part) */
typedef struct
{
  uint16_t table;                 /* file position of rhythm subroutine table */
  uint16_t rstack[PMD_RHYTHM_STACK];
  uint8_t  rsp;                   /* stack pointer, 0 = empty */
  uint8_t  master_vol;            /* OPNA reg $11, 0-63 */
  uint8_t  vol[6];                /* per-instrument volumes, OPNA $18-$1D low 5 bits */
  uint8_t  pan[6];                /* per-instrument pan, bits 7-6 of $18-$1D */
} PMD_RHYTHM;
 
PMD_PART       g_parts[PMD_PARTS];
PMD_RHYTHM     g_rhythm;
uint16_t       g_size;            /* bytes loaded */
uint16_t       g_tone_pos;        /* file position of tone table, 0 = none */
uint8_t        g_segment_list[256];
uint8_t        g_segment_count;
uint8_t        g_current;         /* active list index, 0xFF = unknown */
uint8_t        g_timer_b;
uint8_t        g_tempo_48;
uint8_t        g_mix;             /* shadow of SSG register 7 */
uint8_t        g_noise;           /* SSG noise period */
uint8_t        g_noise_last;
bool           g_tie;
uint8_t        g_unknown_cmd;     /* last command that ended a part */
uint8_t        g_unknown_arg;
 
/* =========================================================
 * Function declarations
 * ========================================================= */

static uint8_t read_byte(const uint16_t pos);
static void write_byte(const uint16_t pos, const uint8_t value);
static uint16_t read_word(const uint16_t pos);
static uint16_t to_position(const uint16_t offset);
static void fm_write(const PMD_PART *part, const uint8_t reg, const uint8_t value);
static void key_off(const PMD_PART *part);

static bool soft_env(PMD_PART *p);
static void ssg_keyoff(PMD_PART *p);
static void ssg_volume(const PMD_PART *p);
static void ssg_mixer(const PMD_PART *part, const bool on);
static void step_part(PMD_PART *part);

#endif /* __PMD_H */