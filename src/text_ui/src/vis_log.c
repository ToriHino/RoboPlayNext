/* vis_log.c - RESIDENT part of the register-write log.
 *
 * The VIS_* macros in vis_hooks.h append the few registers the bars care about to the small RAM
 * log below.  This file must stay in resident memory (page 0): it is called from the audio device
 * wrappers while the player binary is mapped on page 1.
 */

#include "vis_log.h"

__at(RAM_VIS_LOG_ADDR) uint8_t g_vis_log_buf[VIS_LOG_SIZE * 3];

uint16_t g_vis_log_mask = 0; /* explicit initialisers: valid even before the first vis_init() */
uint8_t *g_vis_log_wp   = g_vis_log_buf;
uint8_t  g_vis_idle     = 1; /* 1 = no displayed bar is decaying (all held or zero) */

uint8_t *const g_vis_log_end =
    g_vis_log_buf + sizeof g_vis_log_buf; /* link-time constant (lives in the code area) */

/* SID registers the hook looks at: voice control / AD / SR (4..6, 11..13, 18..20), filter routing
 * (23), mode+volume (24) */
const uint8_t g_vis_f_sid_tab[25] = {0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 1, 1,
                                     1, 0, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1};

/* ------------------------------------------------------------------ */
/* vis_log_push                                                       */
/*                                                                    */
/* Called by the VIS_* macros for registers that matter               */
/*                                                                    */
/*   A = register, DE = (tag << 8) | value.                           */
/* Entry layout: tag, reg, value.                                     */
/* ------------------------------------------------------------------ */

/* hand-written: SDCC builds an IX frame for the C version (~250 T-states); this is ~115 */
void vis_log_push(uint8_t reg, uint16_t tagval) __naked
{
  (void) reg;
  (void) tagval;
  // clang-format off
  __asm
    ld      hl, (_g_vis_log_wp)
    ld      c, a                       ; C = reg
    ld      a, (_g_vis_log_end)        ; write pointer at the end of the buffer?
    cp      a, l
    jr     nz, 00001$
    ld      a, (_g_vis_log_end + 1)
    cp      a, h
    jr     nz, 00001$
    ld         hl, #_g_vis_log_buf
  00001$:
    ld      (hl), d                    ; tag
    inc     hl
    ld      (hl), c                    ; reg
    inc     hl
    ld      (hl), e                    ; value
    inc     hl
    ld      (_g_vis_log_wp), hl
    ret
  __endasm;
  // clang-format on
}