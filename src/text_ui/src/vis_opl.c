/* vis_opl.c - OPL hook (YM3812 / YMF262 / OPL4 FM; array 0 and 1) */

#pragma codeseg CODE_PAGE_1

#include "visualizer.h"
#include "vis_hooks.h"

#define VIS_NOTE_SHIFT 5     /* retrigger when the F-number moved by more than 1/32 (~half a semitone) */

static uint8_t  opl_tl    [2][0x16];   /* shadow of regs 0x40..0x55 */
static uint8_t  opl_fn    [2][9];      /* F-number low byte, regs A0..A8 */
static uint8_t  opl_key   [2][9];      /* previous key-on bit */
static uint16_t opl_anchor[2][9];      /* pitch (block<<10 | fnum) at the last trigger */
static uint8_t  opl_rhy;               /* previous rhythm bits (BD & 0x1F, 0 if rhythm off) */

/* channel -> carrier TL offset (reg 0x40 + offset) */
static const uint8_t carrier_off[9] = { 3, 4, 5, 0x0B, 0x0C, 0x0D, 0x13, 0x14, 0x15 };
/* BD bit k -> TL offset of that drum:  HH, CY, TOM, SD, BD */
static const uint8_t rhythm_off[5]  = { 0x11, 0x15, 0x12, 0x14, 0x13 };

#define TL_LEVEL(tl)  ((uint8_t)((63 - ((tl) & 0x3F)) << 2))   /* 0..252 */

/* 1 if the note moved far enough from the pitch it was triggered at */
static uint8_t note_changed(uint16_t anchor, uint16_t now)
{
    uint16_t a = anchor & 0x3FF, n = now & 0x3FF, d;
    if ((anchor ^ now) & 0x1C00) return 1;                 /* block changed: octave jump */
    d = (n > a) ? n - a : a - n;
    return d > (a >> VIS_NOTE_SHIFT);
}

void vis_opl(uint8_t array, uint8_t reg, uint8_t val)
{
    uint8_t  ch, key, slot, rb, bit, k;
    uint16_t pitch;

    if (reg < 0x40) return;                                /* most writes fall out here */

    if (reg <= 0x55) { opl_tl[array][reg - 0x40] = val; return; }

    if (reg < 0xB0) {
        if (reg >= 0xA0 && reg <= 0xA8) opl_fn[array][reg - 0xA0] = val;   /* shadow only */
        return;
    }

    if (reg <= 0xB8) {                                     /* key + block + F-number high */
        ch    = reg - 0xB0;
        slot  = VIS_OPL_BASE + ch + (array ? 9 : 0);
        key   = val & 0x20;
        pitch = ((uint16_t)(val & 0x1F) << 8) | opl_fn[array][ch];

        if (key) {
            if (!opl_key[array][ch] || note_changed(opl_anchor[array][ch], pitch)) {
                vis_trigger(slot, TL_LEVEL(opl_tl[array][carrier_off[ch]]));
                opl_anchor[array][ch] = pitch;
            }
        } else if (opl_key[array][ch]) {
            vis_release(slot);
        }
        opl_key[array][ch] = key;
        return;
    }

    if (reg == 0xBD && array == 0) {                       /* rhythm: 5 extra slots after the 18 FM ones */
        rb = (val & 0x20) ? (val & 0x1F) : 0;              /* bits only count in rhythm mode */
        for (k = 0, bit = 1; k < 5; k++, bit <<= 1) {
            if ((rb & bit) && !(opl_rhy & bit))
                vis_trigger(VIS_OPL_BASE + 18 + k, TL_LEVEL(opl_tl[0][rhythm_off[k]]));
            else if (!(rb & bit) && (opl_rhy & bit))
                vis_release(VIS_OPL_BASE + 18 + k);
        }
        opl_rhy = rb;
    }
}

void vis_opl_reset(void)
{
    uint8_t i;
    for (i = 0; i < sizeof opl_tl;  i++) ((uint8_t *)opl_tl)[i]  = 0;
    for (i = 0; i < sizeof opl_fn;  i++) ((uint8_t *)opl_fn)[i]  = 0;
    for (i = 0; i < sizeof opl_key; i++) ((uint8_t *)opl_key)[i] = 0;
    for (i = 0; i < sizeof opl_anchor / 2; i++) ((uint16_t *)opl_anchor)[i] = 0;
    opl_rhy = 0;
}
