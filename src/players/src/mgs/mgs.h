/*
 * MGS: MGSDRV music format player implementation for RoboPlay
 */

#ifndef __MGS_PLAYER_H
#define __MGS_PLAYER_H

#include <stdint.h>
#include <stdbool.h>

/* =========================================================
 * Constants
 * ========================================================= */

#define MGS_MAX_TRACKS      18
#define MGS_MAX_PATCHES     32
#define MGS_MAX_ENVS        32
#define MGS_WAVE_SIZE       32
#define MGS_MAX_WAVES       32
#define MGS_OPLL_PATCH_SIZE 8
#define MGS_LOOP_DEPTH      6  /* nested [ ... ] per track          */
#define MGS_RHYTHM_TRACK    15 /* rhythm track when #opll_mode = 1  */
#define MGS_TEMPO_TABLE_LEN 48 /* bytes following a 0x41 tempo cmd  */

#define MGS_FLAG_COMPRESSED   0x80
#define MGS_FLAG_DIS_MGSRC    0x40
#define MGS_FLAG_MACHINE_MASK 0x38
#define MGS_FLAG_LFO_MODE     0x02
#define MGS_FLAG_OPLL_MODE    0x01

/*
 * Default note tables, copied from the data tables of MGSDRV.COM v3.18
 * (same 12 x 16-bit C..B layout as #opll_tune / #psg_tune).
 *
 * OPLL: F-number (9 bit). MGSDRV writes block = the Dn operand (o1 -> block 0,
 *       o4 -> block 3), so FM is one octave below PSG/SCC for the same o
 *       number (checked in the driver's note routine at 0x72A0).
 * PSG : period for octave 1 (C1 = 32.7 Hz, clock 1.789773 MHz); each higher
 *       octave halves it with a plain shift right (MGSDRV truncates).
 *       The SCC uses the same values: its clock is twice the PSG clock but
 *       it divides by 32 instead of 16.
 */
static const uint16_t g_default_opll_fnum[12]  = {0x0AC, 0x0B6, 0x0C2, 0x0CD, 0x0D9, 0x0E6,
                                                  0x0F4, 0x102, 0x111, 0x122, 0x133, 0x145};
static const uint16_t g_default_psg_period[12] = {0x0D5D, 0x0C9C, 0x0BE7, 0x0B3C, 0x0A9B, 0x0A02,
                                                  0x0973, 0x08EB, 0x086B, 0x07F2, 0x0780, 0x0714};

typedef enum
{
  MGS_CH_PSG0 = 0,
  MGS_CH_PSG1,
  MGS_CH_PSG2,
  MGS_CH_SCC0,
  MGS_CH_SCC1,
  MGS_CH_SCC2,
  MGS_CH_SCC3,
  MGS_CH_SCC4,
  MGS_CH_OPLL0,
  MGS_CH_OPLL_LAST = MGS_CH_OPLL0 + 8,
  MGS_CH_COUNT
} mgs_channel_t;

/* =========================================================
 * Data structures
 * ========================================================= */

/* Software envelope (@e) or ADSR (@r). The definitions are not copied:
 * 'data' points into the song buffer (NULL = undefined). */
typedef struct
{
  const uint8_t *data;       /* @e: command stream, @r: al ar dr sl sr rr */
  uint8_t        length;     /* @e stream length, 0 for @r                 */
  uint8_t        mode;       /* 0-3                                        */
  uint8_t        noise_freq; /* 0-31                                       */
  bool           adsr_style; /* true = @r                                  */
} mgs_envelope_t;

typedef struct
{
  uint8_t *start; /* first byte after the '[' operands */
  uint8_t  count; /* remaining passes, 0 = infinite    */
} mgs_loop_t;

typedef struct
{
  bool          active;
  bool          rhythm; /* OPLL rhythm track (track 15, #opll_mode 1) */
  bool          looped; /* has wrapped around via '$' or infinite [ ] */
  bool          tie;    /* '&' seen: next note is slurred            */
  uint8_t      *ptr;
  uint8_t      *loop_ptr;    /* '$' loop point, NULL = none               */
  uint16_t      step;        /* ticks left in current note/rest           */
  uint16_t      gate;        /* ticks until key-off, 0 = none pending     */
  uint16_t      default_len; /* 'l': ticks 1..256 (frames in legacy 0x43)  */
  uint8_t       phase;       /* tick position in the 192-tick bar, 0..192 */
  uint8_t       note;        /* 0..11 = C..B, 12 = rest                   */
  uint8_t       octave;      /* 0-based: value of the 'Dn' operand        */
  uint8_t       volume;
  uint8_t       patch;
  int16_t       detune;
  uint8_t       q;
  mgs_channel_t out_ch;

  /* command state */
  uint8_t release; /* 'k': PSG/SCC release, frames per volume step */
  uint8_t rel_cnt;
  uint8_t last_vol;  /* last volume written (chip scale 0..15)    */
  uint8_t out_vol;   /* volume register cache, 0xFF = unknown     */
  bool    keyed_off; /* PSG/SCC: note released                    */

  /* software envelope (@e) state, PSG/SCC tracks */
  const uint8_t *env_ptr; /* command stream, NULL = none               */
  uint8_t        env_len;
  uint8_t        env_pos;
  uint8_t        env_loop;  /* '[' (0x40) position                       */
  uint8_t        env_wait;  /* frames left on the current step           */
  uint8_t        env_slope; /* length of the running slope, 0 = none     */
  uint8_t        env_vol;   /* current envelope level 0..15              */
  uint8_t        env_frac;  /* slope remainder                           */
  uint8_t        env_dabs;  /* |target - start| of the running slope     */
  bool           env_dneg;
  uint8_t        psg_mode;     /* 'En' 0..3                                 */
  uint8_t        hw_env;       /* 's' shape, 0xFF = none                    */
  bool           hw_env_on;    /* 'so' / 'sf'                               */
  uint16_t       hw_env_speed; /* 'm'                                       */

  uint8_t    loop_depth;
  mgs_loop_t loops[MGS_LOOP_DEPTH];
} mgs_track_t;

typedef struct
{
  uint8_t *song;
  uint16_t song_size;

  char version[4];
  char title[64];

  uint8_t *bin_header;
  uint16_t tempo;      /* current tempo (0x41 changes it)   */
  uint16_t tempo_init; /* tempo from the binary header      */
  bool     opll_rhythm;
  uint16_t track_offset[MGS_MAX_TRACKS];

  const uint8_t *patches[MGS_MAX_PATCHES]; /* 8 bytes each, NULL = undefined */
  const uint8_t *waves[MGS_MAX_WAVES];     /* 32 bytes each, NULL = undefined */
  mgs_envelope_t envs[MGS_MAX_ENVS];

  /* Optional #psg_tune / #opll_tune (12 words each, note C..B) */
  uint16_t        psg_tune[12];
  uint16_t        opll_tune[12];
  const uint16_t *psg_tab;  /* active period table              */
  const uint16_t *opll_tab; /* active F-number table            */

  uint8_t       *song_end;    /* first byte behind the song        */
  const uint8_t *scc_wave[5]; /* waveform loaded per SCC channel   */
  const uint8_t *opll_voice;  /* patch loaded in OPLL regs 0-7     */

  mgs_track_t tracks[MGS_MAX_TRACKS];
  uint8_t     psg_mixer;     /* shadow of PSG R#7                 */
  uint8_t     rhythm_vol[5]; /* BD SD TOM CYM HH, 0..15           */
  uint8_t     bad_cmd;       /* last unknown opcode that stopped a track */
  bool        playing;
} mgs_player_t;

/* =========================================================
 * Player globals
 * ========================================================= */

#define g mgs_state /* also used by the assembly */
mgs_player_t g;

/* =========================================================
 * Function declarations
 * ========================================================= */

bool mgs_find_binary_header(const uint8_t *data, uint16_t size, uint16_t *out_offset);
bool mgs_parse_binary_header(void);
bool mgs_parse_track0(void);

static void parse_ascii_header(void);
static bool uncompress_song(uint16_t bh_off);
static void rhythm_init(void);
static void silence_all(void);
static void preload_opll_custom(void);
static void build_frame_table(uint16_t tempo);
void        mgs_command(mgs_track_t *t);
void        stop_track(mgs_track_t *t);
void        apply_opll_patch(uint8_t patch);
void        rhythm_keyon(uint8_t bits);
void        rhythm_keyoff(void);
void        track_keyoff(mgs_track_t *t);
void        psg_raw_write(uint8_t reg, uint8_t val);

#endif /* __MGS_PLAYER_H */