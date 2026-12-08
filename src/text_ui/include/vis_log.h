/* vis_log.h - RESIDENT side of the register-write log.
 *
 * The wrappers in player_interface (always mapped) append the few registers the bars care about
 * to a small RAM log; one call into the vis page per tick (vis_tick) replays that log through the
 * chip hooks and redraws.  This replaces "one page swap per register write" by "one per tick".
 *
 * Everything declared here must live in resident memory (not in the swapped code page).
 */
#ifndef __VIS_LOG_H
#define __VIS_LOG_H

#include <stdint.h>

#define RAM_VIS_LOG_ADDR 0xC000
#define VIS_LOG_SIZE     256      /* entries of 3 bytes; if full, the log is replayed early (never dropped) */

/* chip kinds = bits of vis_log_mask, derived from the layout by vis_init() (order = slot order in visualizer.h) */
#define VIS_M_OPL    0x01
#define VIS_M_OPLL   0x02
#define VIS_M_OPM    0x04
#define VIS_M_OPL4W  0x08
#define VIS_M_PSG    0x10
#define VIS_M_SCC    0x20
#define VIS_M_SAA    0x40
#define VIS_M_SID    0x80
#define VIS_M_ADPCM  0x100
#define VIS_M_MIDI   0x200
#define VIS_M_OPNA   0x400

#define VIS_TV(tag, val)  ((uint16_t)(((uint16_t)(tag) << 8) | (uint8_t)(val)))

/* log entry tags = dispatch index in the replay */
enum
{
  VIS_T_OPL0, VIS_T_OPL1, VIS_T_OPLL, VIS_T_OPM, VIS_T_OPL4W,
  VIS_T_PSG0, VIS_T_PSG1, VIS_T_SCC, VIS_T_SAA, VIS_T_SID, VIS_T_ADPCM,
  VIS_T_MIDI, VIS_T_OPNA0, VIS_T_OPNA1
};

extern const uint8_t g_vis_f_sid_tab[25];                              /* register filter of the SID hook, see VIS_F_SID */

extern __at(RAM_VIS_LOG_ADDR) uint8_t g_vis_log_buf[VIS_LOG_SIZE * 3]; /* tag, reg, value */

extern uint16_t g_vis_log_mask;                                        /* chips currently on screen; 0 = log disabled */
extern uint8_t *g_vis_log_wp;                                          /* write pointer */

/* vis_log_push(reg, tagval): reg travels in A, tagval = (tag << 8) | value in DE (sdcccall(1)). */
void vis_log_push(uint8_t reg, uint16_t tagval);

#endif /* __VIS_LOG_H */