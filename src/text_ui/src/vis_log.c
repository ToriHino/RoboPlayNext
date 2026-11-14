/* vis_log.c - RESIDENT part of the register-write log.
 *
 * The VIS_* macros in vis_hooks.h append the few registers the bars care about to the small RAM
 * log below.  This file must stay in resident memory (page 0): it is called from the audio device
 * wrappers while the player binary is mapped on page 1.
 */

#include "vis_log.h"

uint16_t vis_log_mask = 0;                 /* explicit initialisers: valid even before the first vis_init() */
uint8_t  vis_log_buf[VIS_LOG_SIZE * 3];
uint8_t *vis_log_wp   = vis_log_buf;
uint8_t  vis_idle     = 1;                 /* 1 = no displayed bar is decaying (all held or zero): vis_tick() may skip the page swap */

uint8_t * const vis_log_end = vis_log_buf + sizeof vis_log_buf;   /* link-time constant (lives in the code area) */

/* SID registers the hook looks at: voice control / AD / SR (4..6, 11..13, 18..20), filter routing (23), mode+volume (24) */
const uint8_t vis_f_sid_tab[25] = {
    0, 0, 0, 0, 1, 1, 1,   0, 0, 0, 0, 1, 1, 1,   0, 0, 0, 0, 1, 1, 1,   0, 0, 1, 1
};

/* ------------------------------------------------------------------ */
/* vis_log_push - called by the VIS_* macros for registers that matter */
/*   A = register, DE = (tag << 8) | value.  Entry layout: tag, reg, value.   */
/* ------------------------------------------------------------------ */

/* hand-written: SDCC builds an IX frame for the C version (~250 T-states); this is ~115 */
void vis_log_push(uint8_t reg, uint16_t tagval) __naked
{
    (void)reg; (void)tagval;
    __asm
        ld      hl, (_vis_log_wp)
        ld      c, a                       ; C = reg
        ld      a, (_vis_log_end)          ; write pointer at the end of the buffer?
        cp      a, l
        jr     nz, 00001$
        ld      a, (_vis_log_end + 1)
        cp      a, h
        jr     nz, 00001$
        // push    de                         ; full: replay it now (one extra page swap), never drop an entry
        // push    bc
        // ld      de, #0x0000
        // ld      hl, #_vis_replay_cb
        // call    _page_mapping_run_on_p2    ; empties the log: vis_log_wp = vis_log_buf      TODO
        // pop     bc
        // pop     de
        // ld      hl, (_vis_log_wp)
        ld         hl, #_vis_log_buf
    00001$:
        ld      (hl), d                    ; tag
        inc     hl
        ld      (hl), c                    ; reg
        inc     hl
        ld      (hl), e                    ; value
        inc     hl
        ld      (_vis_log_wp), hl
        ret
    __endasm;
}