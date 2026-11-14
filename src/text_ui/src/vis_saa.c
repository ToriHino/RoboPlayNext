/* vis_saa.c - SAA1099 hook (Creative Music System / Game Blaster: 2 chips x 6 channels) */

#pragma codeseg CODE_PAGE_1

#include "visualizer.h"
#include "vis_hooks.h"

#define VIS_SAA_ENV_RATE  8    /* bar decay per tick for one-shot envelope shapes (~0.5 s from full at 60 Hz) */

static uint8_t saa_amp  [2][6];   /* max(left, right) amplitude nibble, regs 0x00..0x05 */
static uint8_t saa_tone [2];      /* reg 0x14: bit n = tone enabled on channel n */
static uint8_t saa_noise[2];      /* reg 0x15: bit n = noise enabled on channel n */
static uint8_t saa_ena  [2];      /* reg 0x1C bit 0: sound enable */
static uint8_t saa_env  [2][2];   /* regs 0x18 / 0x19 (envelope generator 0 -> channel 2, 1 -> channel 5) */
static uint8_t saa_run  [2][2];   /* envelope already started for that channel */

static void saa_update(uint8_t chip, uint8_t ch)
{
    uint8_t a    = saa_amp[chip][ch];
    uint8_t slot = VIS_SAA_BASE + chip * 6 + ch;
    uint8_t e    = (ch == 2) ? 0 : (ch == 5) ? 1 : 2;           /* 2 = no envelope on this channel */
    uint8_t mode;
    uint8_t on   = (saa_ena[chip] & 1) && (((saa_tone[chip] | saa_noise[chip]) >> ch) & 1) && a;

    if (!on) {                                                  /* silent */
        if (e < 2) saa_run[chip][e] = 0;
        vis_release(slot);
        return;
    }
    if (e < 2 && (saa_env[chip][e] & 0x80)) {                   /* envelope controls this channel's amplitude */
        mode = (saa_env[chip][e] >> 1) & 7;
        if (mode == 0) {                                        /* shape 0: zero amplitude */
            vis_release(slot);
            return;
        }
        if (!saa_run[chip][e]) {                                /* start once; re-writes of amp/mixer leave it alone */
            saa_run[chip][e] = 1;
            vis_trigger(slot, (a << 4) | a);
            if (!(mode & 1)) vis_rate[slot] = VIS_SAA_ENV_RATE; /* 2, 4, 6: single shot, ends silent (approximation) */
        }                                                       /* 1, 3, 5, 7: maximum / repetitive: steady bar */
    } else {                                                    /* plain amplitude: follow it */
        if (e < 2) saa_run[chip][e] = 0;
        vis_trigger(slot, (a << 4) | a);
    }
}

void vis_saa(uint8_t chip, uint8_t reg, uint8_t val)
{
    uint8_t ch, l, r;

    if (reg < 6) {                                              /* amplitude ch0..5: low nibble left, high nibble right */
        l = val & 0x0F; r = val >> 4;
        saa_amp[chip][reg] = (l > r) ? l : r;
        saa_update(chip, reg);
        return;
    }
    if (reg < 0x14) return;                                     /* frequency, octave */

    if (reg == 0x14) {                                          /* tone enable */
        saa_tone[chip] = val;
        for (ch = 0; ch < 6; ch++) saa_update(chip, ch);
        return;
    }
    if (reg == 0x15) {                                          /* noise enable */
        saa_noise[chip] = val;
        for (ch = 0; ch < 6; ch++) saa_update(chip, ch);
        return;
    }
    if (reg < 0x18) return;                                     /* 0x16, 0x17: noise generator clocks */

    if (reg < 0x1A) {                                           /* envelope generators 0 / 1: a write restarts the envelope */
        ch = reg - 0x18;
        saa_env[chip][ch] = val;
        saa_run[chip][ch] = 0;
        saa_update(chip, ch ? 5 : 2);
        return;
    }
    if (reg == 0x1C) {                                          /* sound enable (bit 0) / reset (bit 1) */
        saa_ena[chip] = val & 1;
        if (val & 2) saa_run[chip][0] = saa_run[chip][1] = 0;   /* reset restarts the envelopes */
        for (ch = 0; ch < 6; ch++) saa_update(chip, ch);
    }
}

void vis_saa_reset(void)                                        /* called from vis_hook_reset() */
{
    uint8_t c, i;
    for (c = 0; c < 2; c++) {
        saa_tone[c] = saa_noise[c] = saa_ena[c] = 0;            /* chip comes up with sound disabled */
        saa_env[c][0] = saa_env[c][1] = saa_run[c][0] = saa_run[c][1] = 0;
        for (i = 0; i < 6; i++) saa_amp[c][i] = 0;
    }
}
