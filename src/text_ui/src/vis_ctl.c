/* vis_ctl.c - RESIDENT part while player is active: the public vis API, the register-write log and the chip mask.
 *
 */
#include "vis_core.h"
#include "vis_log.h"
#include "page_mapping.h"

uint16_t vis_log_mask = 0;                 /* explicit initialisers: valid even before the first vis_init() */
uint8_t  vis_log_buf[VIS_LOG_SIZE * 3];
uint8_t *vis_log_wp   = vis_log_buf;
uint8_t  vis_idle     = 1;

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
        jr      nz, 00001$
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

/* chip kinds touched by a layout -> bits of vis_log_mask (bit k <-> slots bounds[k]..bounds[k+1]-1) */
static uint16_t layout_mask(const vis_group_t *g, uint8_t n)
{
    static const uint8_t bounds[10] = {
        VIS_OPL_BASE, VIS_OPLL_BASE, VIS_OPM_BASE, VIS_OPL4W_BASE,
        VIS_PSG_BASE, VIS_SCC_BASE,  VIS_SAA_BASE, VIS_SID_BASE, VIS_ADPCM_BASE, VIS_MAX_CH
    };
    uint16_t m = 0;
    uint8_t i, k, lo, hi;

    for (i = 0; i < n; i++) {
        lo = g[i].first;
        hi = g[i].first + g[i].count;
        for (k = 0; k < 9; k++)
            if (lo < bounds[k + 1] && hi > bounds[k]) m |= (uint16_t)(1U << k);
    }
    return m;
}

/* ------------------------------------------------------------------ */
/* public API                                                          */
/* ------------------------------------------------------------------ */
uint8_t vis_init(const vis_group_t *g, uint8_t n, uint8_t top_row)
{
    vis_log_mask = 0;                                       /* nothing is logged while (re)initialising */
    vis_log_wp   = vis_log_buf;
    uint8_t result = vis_core_init(g, n, top_row);
    if (result) vis_log_mask = layout_mask(g, n);           /* only chips that are on screen get logged */
    return result;
}

void vis_reset(void)
{
    vis_log_wp = vis_log_buf;                               /* pending writes belong to the old song */
    vis_core_reset();
}

void vis_tick(void)
{
    if (vis_log_wp == vis_log_buf && vis_idle) return;      /* nothing logged, nothing moving: no page swap */
    vis_replay();                                           /* replay the log, empty it */
    vis_core_tick();                                        /* replay the log, decay, draw */
}

void vis_off(void)
{
    vis_log_mask = 0;
    vis_log_wp   = vis_log_buf;
    vis_core_off();
}
