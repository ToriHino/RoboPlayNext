
#pragma codeseg CODE_PAGE_1

#include "visualizer.h"
#include "vis_hooks.h"

#ifndef VIS_TICK_HZ
#define VIS_TICK_HZ 60
#endif
/* One full envelope ramp lasts 256*EP / 1.7898 MHz seconds.  The bar (dB-linear, 0..255) should
   cross its whole range in that time, i.e. 255 / (ticks per ramp) per tick  =  K / EP. */
#define PSG_ENV_K  ((uint16_t)(1782800UL / VIS_TICK_HZ))

static uint8_t  psg_amp  [2][3];   /* regs 8..10 & 0x1F  (bit 4 = envelope mode) */
static uint8_t  psg_mix  [2];      /* reg 7: bit n = tone n off, bit n+3 = noise n off */
static uint16_t psg_ep   [2];      /* regs 11/12: envelope period */
static uint8_t  psg_shape[2];      /* reg 13 & 0x0F */
static uint8_t  psg_run  [2][3];   /* envelope already started for this channel */

/* envelope shapes that end silent: 0..7 (C=0), 9 and 15.  Others repeat (8,10,12,14) or end at max (11,13) */
static uint8_t ends_silent(uint8_t s)
{
    if (!(s & 8)) return 1;                                     /* C = 0: one shot */
    return (s & 1) && !(((s >> 2) ^ (s >> 1)) & 1);            /* hold, ending at zero */
}

static uint8_t env_rate(uint8_t chip)                           /* bar decay per tick for the current shape */
{
    uint16_t ep = psg_ep[chip], r;
    if (!ends_silent(psg_shape[chip])) return VIS_RATE_HOLD;    /* repeating / held high: steady bar */
    if (ep == 0) return 255;
    r = PSG_ENV_K / ep;
    if (r > 255) return 255;
    return r ? (uint8_t)r : 1;
}

static void psg_update(uint8_t chip, uint8_t ch)
{
    uint8_t a    = psg_amp[chip][ch];
    uint8_t v    = a & 0x0F;
    uint8_t slot = VIS_PSG_BASE + chip * 3 + ch;
    uint8_t on   = ((uint8_t)~psg_mix[chip] & ((1 << ch) | (8 << ch))) != 0;   /* tone or noise enabled */

    if (!on || (!(a & 0x10) && v == 0)) {                       /* silent */
        psg_run[chip][ch] = 0;
        vis_release(slot);
        return;
    }
    if (a & 0x10) {                                             /* envelope mode: start once, then leave it alone */
        if (!psg_run[chip][ch]) {
            psg_run[chip][ch] = 1;
            vis_trigger(slot, 255);
            vis_rate[slot] = env_rate(chip);
        }
    } else {                                                    /* fixed volume: follow it */
        psg_run[chip][ch] = 0;
        vis_trigger(slot, (v << 4) | v);
    }
}

void vis_psg(uint8_t chip, uint8_t reg, uint8_t val)
{
    uint8_t ch;

    if (reg < 7) return;                                        /* tone / noise periods */

    if (reg == 7) {                                             /* mixer */
        psg_mix[chip] = val;
        for (ch = 0; ch < 3; ch++) psg_update(chip, ch);
        return;
    }
    if (reg < 11) {                                             /* amplitude A, B, C */
        ch = reg - 8;
        psg_amp[chip][ch] = val & 0x1F;
        psg_update(chip, ch);
        return;
    }
    if (reg < 13) {                                             /* envelope period low / high */
        if (reg == 11) psg_ep[chip] = (psg_ep[chip] & 0xFF00) | val;
        else           psg_ep[chip] = (psg_ep[chip] & 0x00FF) | ((uint16_t)val << 8);
        return;
    }
    if (reg == 13) {                                            /* envelope shape: restarts the envelope */
        psg_shape[chip] = val & 0x0F;
        for (ch = 0; ch < 3; ch++)
            if (psg_amp[chip][ch] & 0x10) { psg_run[chip][ch] = 0; psg_update(chip, ch); }
    }
}

void vis_psg_reset(void)                                        /* call from vis_hook_reset() */
{
    uint8_t c, i;
    for (c = 0; c < 2; c++) {
        psg_mix[c] = 0xFF; psg_ep[c] = 0; psg_shape[c] = 0;
        for (i = 0; i < 3; i++) psg_amp[c][i] = psg_run[c][i] = 0;
    }
}
