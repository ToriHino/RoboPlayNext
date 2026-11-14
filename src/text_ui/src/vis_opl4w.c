
#pragma codeseg CODE_PAGE_1

#include "visualizer.h"
#include "vis_hooks.h"

#define OPL4W_LEVEL(tl)  ((uint8_t)((127 - (tl)) << 1))        /* TL 0..127 -> 254..0 */

static uint8_t  opl4_fl    [24];   /* F-number low 7 bits   (reg 0x20+ch, bits 7..1) */
static uint8_t  opl4_oh    [24];   /* octave / reverb / F-number high 3 bits (reg 0x38+ch) */
static uint8_t  opl4_tl    [24];   /* total level 0..127    (reg 0x50+ch, bits 7..1) */
static uint8_t  opl4_key   [24];   /* previous key-on bit   (reg 0x68+ch, bit 7) */
static uint16_t opl4_anchor[24];   /* (octave<<10 | F-number) at the last trigger */

/* the effective pitch ratio is (1024 + F) / 1024 * 2^octave, so compare F against 1024 + F */
static uint8_t note_changed(uint16_t anchor, uint16_t now)
{
    uint16_t a = anchor & 0x3FF, n = now & 0x3FF, d;
    if ((anchor ^ now) & 0x3C00) return 1;                     /* octave changed */
    d = (n > a) ? n - a : a - n;
    return d > ((a + 1024) >> 5);                              /* more than ~half a semitone */
}

void vis_opl4w(uint8_t reg, uint8_t val)
{
    uint8_t  ch;
    uint16_t pitch;

    if (reg < 0x20) return;                                    /* wave number low, ... */
    if (reg >= 0x80) return;                                   /* LFO, envelope, mixer, ... */

    if (reg < 0x38) {                                          /* F-number low (+ wave number bit 8) */
        opl4_fl[reg - 0x20] = val >> 1;
        return;
    }
    if (reg < 0x50) {                                          /* octave, pseudo reverb, F-number high */
        ch = reg - 0x38;
        opl4_oh[ch] = val;
        if (opl4_key[ch]) {                                    /* note change with the key held */
            pitch = ((uint16_t)(val >> 4) << 10) | ((uint16_t)(val & 7) << 7) | opl4_fl[ch];
            if (note_changed(opl4_anchor[ch], pitch)) {
                vis_trigger(VIS_OPL4W_BASE + ch, OPL4W_LEVEL(opl4_tl[ch]));
                opl4_anchor[ch] = pitch;
            }
        }
        return;
    }
    if (reg < 0x68) {                                          /* total level */
        ch = reg - 0x50;
        opl4_tl[ch] = val >> 1;
        if (opl4_key[ch])                                      /* volume is only the TL: follow it while held */
            vis_trigger(VIS_OPL4W_BASE + ch, OPL4W_LEVEL(opl4_tl[ch]));
        return;
    }
                                                               /* 0x68..0x7F: key on / damp / pan */
    ch = reg - 0x68;
    if (val & 0x80) {
        if (!opl4_key[ch]) {
            vis_trigger(VIS_OPL4W_BASE + ch, OPL4W_LEVEL(opl4_tl[ch]));
            opl4_anchor[ch] = ((uint16_t)(opl4_oh[ch] >> 4) << 10) | ((uint16_t)(opl4_oh[ch] & 7) << 7) | opl4_fl[ch];
            opl4_key[ch] = 1;
        }
    } else if (opl4_key[ch]) {
        vis_release(VIS_OPL4W_BASE + ch);
        opl4_key[ch] = 0;
    }
}

void vis_opl4w_reset(void)                                     /* call from vis_hook_reset() */
{
    uint8_t i;
    for (i = 0; i < 24; i++) opl4_fl[i] = opl4_oh[i] = opl4_tl[i] = opl4_key[i] = 0;
    for (i = 0; i < 24; i++) opl4_anchor[i] = 0;
}
