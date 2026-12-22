/* vis_hooks.h - one macro per chip for resident device register-write wrappers.
 *
 * Each macro costs a mask test (nothing on screen for that chip: done) and a range test (register
 * not used by the bars: done); only registers that matter are appended to the log.  The hooks
 * themselves run later, once per tick, in the vis page.  With VIS_ENABLE undefined every macro
 * expands to nothing.
 *
 * The arguments are evaluated more than once: pass plain variables or constants, no side effects.
 *
 * KEEP IN SYNC with the hooks: a register the hook uses must pass its VIS_F_* filter.
 * tests/test_log.c checks this: random writes through filter+log must give the same bars as direct
 * hook calls.
 */
#ifndef __VIS_HOOKS_H
#define __VIS_HOOKS_H

#include <stdint.h>
#include "vis_log.h"

/* ---- register filters: 1 if the hook looks at (chip, reg) ---- */
#define VIS_F_OPL0(r)                                                                              \
  ((r) >= 0x40 &&                                                                                  \
   ((r) <= 0x55 || ((r) >= 0xA0 && (r) <= 0xA8) || ((r) >= 0xB0 && (r) <= 0xB8) || (r) == 0xBD))

#define VIS_F_OPL1(r)                                                                              \
  ((r) >= 0x40 && ((r) <= 0x55 || ((r) >= 0xA0 && (r) <= 0xA8) || ((r) >= 0xB0 && (r) <= 0xB8)))
#define VIS_F_OPM(r) ((r) == 0x08 || ((r) >= 0x20 && (r) <= 0x2F) || ((r) >= 0x60 && (r) <= 0x7F))
#define VIS_F_OPLL(r)                                                                              \
  ((r) == 0x0E || ((r) >= 0x10 && (r) <= 0x18) || ((r) >= 0x20 && (r) <= 0x28) ||                  \
   ((r) >= 0x30 && (r) <= 0x38))
#define VIS_F_SCC(r)   ((r) >= 0x8A && (r) < 0xA0 && ((r) & 0x0F) >= 0x0A) /* 0x9800 page */
#define VIS_F_SCCP(r)  ((r) >= 0xAA && (r) < 0xC0 && ((r) & 0x0F) >= 0x0A) /* SCC+ 0xB800 page */
#define VIS_F_PSG(r)   ((r) >= 7)
#define VIS_F_OPL4W(r) ((r) >= 0x20 && (r) < 0x80)
#define VIS_F_SAA(r)                                                                               \
  ((r) < 6 || (r) == 0x14 || (r) == 0x15 || (r) == 0x18 || (r) == 0x19 || (r) == 0x1C)
#define VIS_F_ADPCM(r) ((r) == 0x07)
/* SID players write all 25 registers every frame; both SID banks share the same register filter. */
#define VIS_F_SID(r)                                                                               \
  (((r) <= 0x18 && g_vis_f_sid_tab[(r)]) ||                                                        \
   ((r) >= 0x20 && (r) <= 0x38 && g_vis_f_sid_tab[(r) - 0x20]))
#define VIS_F_MIDI(b) ((b) < 0xF8)
#define VIS_F_OPNA0(r)                                                                             \
  (((r) >= 0x07 && (r) <= 0x0A) || (r) == 0x10 || ((r) >= 0x18 && (r) <= 0x1D) || (r) == 0x28 ||   \
   ((r) >= 0x40 && (r) <= 0x4E) || ((r) >= 0xB0 && (r) <= 0xB2))
#define VIS_F_OPNA1(r)                                                                             \
  ((r) == 0x00 || (r) == 0x0B || ((r) >= 0x40 && (r) <= 0x4E) || ((r) >= 0xB0 && (r) <= 0xB2))

/* ---- the hooks (page 1) ---- */
void vis_opl(uint8_t array, uint8_t reg, uint8_t val); /* OPL2/OPL3/OPL4 FM, array 0 or 1 */
void vis_opm(uint8_t reg, uint8_t val);                /* YM2151 */
void vis_opll(uint8_t reg, uint8_t val);               /* YM2413 */
void vis_scc(uint8_t reg, uint8_t val);                /* SCC offsets in the 0x9800 page */
void vis_psg(uint8_t chip, uint8_t reg, uint8_t val);  /* AY-3-8910 / YM2149, chip 0 or 1 */
void vis_opl4w(uint8_t reg, uint8_t val);              /* OPL4 wave (PCM) registers */
void vis_saa(uint8_t reg, uint8_t val);                /* SoundStar SAA1099 (reg = 0..31) */
void vis_sid(uint8_t reg, uint8_t val);                /* SID (reg = 0..24) */
void vis_adpcm(uint8_t reg, uint8_t val);              /* MSX-AUDIO ADPCM */
void vis_midi(uint8_t reg);                            /* MIDI */
void vis_opna(uint8_t bank, uint8_t reg,
              uint8_t val); /* YM2608 FM, SSG, rhythm, ADPCM-B; bank 0 or 1 */

/* ---- the macros for the resident driver wrappers ---- */
#define VIS_OPL0(reg, val)                                                                         \
  do                                                                                               \
  {                                                                                                \
    if ((g_vis_log_mask & VIS_M_OPL) && VIS_F_OPL0(reg))                                           \
      vis_log_push((reg), VIS_TV(VIS_T_OPL0, val));                                                \
  } while (0)
#define VIS_OPL1(reg, val)                                                                         \
  do                                                                                               \
  {                                                                                                \
    if ((g_vis_log_mask & VIS_M_OPL) && VIS_F_OPL1(reg))                                           \
      vis_log_push((reg), VIS_TV(VIS_T_OPL1, val));                                                \
  } while (0)
#define VIS_OPM(reg, val)                                                                          \
  do                                                                                               \
  {                                                                                                \
    if ((g_vis_log_mask & VIS_M_OPM) && VIS_F_OPM(reg))                                            \
      vis_log_push((reg), VIS_TV(VIS_T_OPM, val));                                                 \
  } while (0)
#define VIS_OPLL(reg, val)                                                                         \
  do                                                                                               \
  {                                                                                                \
    if ((g_vis_log_mask & VIS_M_OPLL) && VIS_F_OPLL(reg))                                          \
      vis_log_push((reg), VIS_TV(VIS_T_OPLL, val));                                                \
  } while (0)
#define VIS_SCC(reg, val)                                                                          \
  do                                                                                               \
  {                                                                                                \
    if ((g_vis_log_mask & VIS_M_SCC) && VIS_F_SCC(reg))                                            \
      vis_log_push((reg), VIS_TV(VIS_T_SCC, val));                                                 \
  } while (0)
/* SCC+ (0xB800 page): registers live at 0xA0..0xBF, logged as SCC offsets */
#define VIS_SCCP(reg, val)                                                                         \
  do                                                                                               \
  {                                                                                                \
    if ((g_vis_log_mask & VIS_M_SCC) && VIS_F_SCCP(reg))                                           \
      vis_log_push((uint8_t) ((reg) - 0x20), VIS_TV(VIS_T_SCC, val));                              \
  } while (0)
#define VIS_PSG(chip, reg, val)                                                                    \
  do                                                                                               \
  {                                                                                                \
    if ((g_vis_log_mask & VIS_M_PSG) && VIS_F_PSG(reg))                                            \
      vis_log_push((reg), VIS_TV(VIS_T_PSG0 + (chip), val));                                       \
  } while (0)
#define VIS_OPL4W(reg, val)                                                                        \
  do                                                                                               \
  {                                                                                                \
    if ((g_vis_log_mask & VIS_M_OPL4W) && VIS_F_OPL4W(reg))                                        \
      vis_log_push((reg), VIS_TV(VIS_T_OPL4W, val));                                               \
  } while (0)
#define VIS_SAA(reg, val)                                                                          \
  do                                                                                               \
  {                                                                                                \
    if ((g_vis_log_mask & VIS_M_SAA) && VIS_F_SAA(reg))                                            \
      vis_log_push((reg), VIS_TV(VIS_T_SAA, val));                                                 \
  } while (0)
#define VIS_SID(reg, val)                                                                          \
  do                                                                                               \
  {                                                                                                \
    if ((g_vis_log_mask & VIS_M_SID) && VIS_F_SID(reg))                                            \
      vis_log_push((reg), VIS_TV(VIS_T_SID, val));                                                 \
  } while (0)
#define VIS_ADPCM(reg, val)                                                                        \
  do                                                                                               \
  {                                                                                                \
    if ((g_vis_log_mask & VIS_M_ADPCM) && VIS_F_ADPCM(reg))                                        \
      vis_log_push((reg), VIS_TV(VIS_T_ADPCM, val));                                               \
  } while (0)
#define VIS_MIDI(byte)                                                                             \
  do                                                                                               \
  {                                                                                                \
    if ((g_vis_log_mask & VIS_M_MIDI) && VIS_F_MIDI(byte))                                         \
      vis_log_push((byte), VIS_TV(VIS_T_MIDI, 0));                                                 \
  } while (0)
#define VIS_OPNA0(reg, val)                                                                        \
  do                                                                                               \
  {                                                                                                \
    if ((g_vis_log_mask & VIS_M_OPNA) && VIS_F_OPNA0(reg))                                         \
      vis_log_push((reg), VIS_TV(VIS_T_OPNA0, val));                                               \
  } while (0)
#define VIS_OPNA1(reg, val)                                                                        \
  do                                                                                               \
  {                                                                                                \
    if ((g_vis_log_mask & VIS_M_OPNA) && VIS_F_OPNA1(reg))                                         \
      vis_log_push((reg), VIS_TV(VIS_T_OPNA1, val));                                               \
  } while (0)

/* per-chip state resets, called from vis_hook_reset() (page 1) */
void vis_opl_reset(void);
void vis_opm_reset(void);
void vis_opll_reset(void);
void vis_scc_reset(void);
void vis_psg_reset(void);
void vis_opl4w_reset(void);
void vis_saa_reset(void);
void vis_sid_reset(void);
void vis_midi_reset(void);
void vis_opna_reset(void);

#endif /* __VIS_HOOKS_H */
