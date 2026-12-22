/* vis.h - per-channel activity bars for RoboPlay (SCREEN 0 / WIDTH 80)
 *
 * Hooks in player_interface set levels (vis_trigger / vis_release), the main loop calls
 * vis_tick() once per frame, which decays the levels and redraws only what changed.
 */
#ifndef VIS_H
#define VIS_H

#include <stdint.h>

#define VIS_BAR_H       4 /* bar height in text rows; 2/4/8 keep the math to shifts */
#define VIS_LEVEL_SHIFT 3 /* 256 / (VIS_BAR_H*8) */
#define VIS_GLYPH_BASE                                                                             \
  0x99 /* first bar glyph in the font; must match patterns.h (24 glyphs: 0x99..0xB0) */

#define VIS_TICK_HZ 60 /* how often vis_tick() is called (30 if you call it every 2nd frame) */

#define VIS_BUFFER 0xBA00

/* Fixed slot ranges in vis_level[]; hooks write here, layouts select from here */
enum
{
  VIS_OPL_BASE   = 0, /* 18 FM + 5 rhythm  (2 OPL arrays x 9 channels, then BD/SD/TOM/CY/HH) */
  VIS_OPLL_BASE  = VIS_OPL_BASE + 23,   /* 9 melodic + 5 rhythm */
  VIS_OPM_BASE   = VIS_OPLL_BASE + 14,  /* 8 */
  VIS_OPL4W_BASE = VIS_OPM_BASE + 8,    /* 24 wave channels */
  VIS_PSG_BASE   = VIS_OPL4W_BASE + 24, /* 3 per PSG, 2 PSGs */
  VIS_SCC_BASE   = VIS_PSG_BASE + 6,    /* 5 */
  VIS_SAA_BASE   = VIS_SCC_BASE + 5,    /* 6 SoundStar channels */
  VIS_SID_BASE   = VIS_SAA_BASE + 6,    /* 3 voices per SID bank */
  VIS_ADPCM_BASE = VIS_SID_BASE + 6,    /* 1 MSX-AUDIO ADPCM */
  VIS_OPNA_BASE  = VIS_ADPCM_BASE + 1,  /* 16: 6 FM, 3 SSG, 6 rhythm (ADPCM-A), 1 ADPCM-B */
  VIS_MIDI_BASE  = VIS_OPNA_BASE + 16,  /* 16 MIDI */
  VIS_MAX_CH     = VIS_MIDI_BASE + 16
};

enum
{
  VIS_SOLID,
  VIS_DITHER,
  VIS_HOLLOW
};

typedef struct
{
  uint8_t     first; /* first slot in vis_level[] */
  uint8_t     count; /* channels to show */
  uint8_t     style; /* VIS_SOLID / VIS_DITHER / VIS_HOLLOW */
  const char *label; /* short tag under the bars, clipped to count */
} vis_group_t;

#define VIS_RATE_HOLD                                                                              \
  2 /* decay per tick while the key is held: none (the tests also run with 2 so retriggers are     \
       visible) */
#define VIS_RATE_REL 12 /* decay per tick after key-off / silence */

extern uint8_t __at(VIS_BUFFER) vis_level[VIS_MAX_CH];
extern uint8_t __at(VIS_BUFFER + VIS_MAX_CH) vis_rate[VIS_MAX_CH];
extern uint8_t
    __at(VIS_BUFFER +
         2 * VIS_MAX_CH) vis_floor[VIS_MAX_CH]; /* a bar decays down to its floor and holds there
                                                   (sustain level); 0 = decay to zero */

extern uint8_t g_vis_idle; /* 1 = no displayed bar is decaying (all held or zero): vis_tick() may
                              skip the page swap */

/* used by the hooks */
#define vis_trigger(slot, lv)                                                                      \
  do                                                                                               \
  {                                                                                                \
    vis_level[slot] = (lv);                                                                        \
    vis_rate[slot]  = VIS_RATE_HOLD;                                                               \
    vis_floor[slot] = 0;                                                                           \
    g_vis_idle      = 0;                                                                           \
  } while (0)
#define vis_release(slot)                                                                          \
  do                                                                                               \
  {                                                                                                \
    vis_rate[slot]  = VIS_RATE_REL;                                                                \
    vis_floor[slot] = 0;                                                                           \
  } while (0)

/* Public API */
void    vis_set_rate(uint16_t deci_hz);
uint8_t vis_init(const vis_group_t *g, uint8_t n,
                 uint8_t top_row); /* 0 = layout does not fit in the visible area */
void    vis_reset(void); /* song change: zero levels, all hook shadows and the pending log */
void vis_tick(void);   /* once per frame, after the player update: replays the log, decays, draws */
void vis_off(void);    /* blank the area and stop logging */
void vis_replay(void); /* replay + empty the log */

void vis_hook_reset(void); /* resets every chip hook */

#endif
