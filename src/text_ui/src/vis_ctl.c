/* vis_ctl.c - RESIDENT part while player is active: the public vis API.
 *
 * The register-write log itself lives in vis_log.c (also resident).  The non-resident parts
 * (renderer, hooks, replay) are pulled in through vis_core.h.
 */
#include "vis_core.h"
#include "vis_log.h"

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