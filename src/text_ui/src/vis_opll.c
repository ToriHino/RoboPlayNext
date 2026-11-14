
#pragma codeseg CODE_PAGE_1

#include "visualizer.h"
#include "vis_hooks.h"

#define VIS_OPLL_RHY_BASE  (VIS_OPLL_BASE + 9)   /* 5 rhythm slots: HH, CYM, TOM, SD, BD (= bit 0..4 of reg 0x0E) */

static uint8_t  opll_fn    [9];     /* F-number low byte, regs 0x10..0x18 */
static uint8_t  opll_r3    [9];     /* regs 0x30..0x38 (instrument<<4 | volume; drum volumes in 0x36..0x38) */
static uint8_t  opll_key   [9];     /* previous key-on bit (reg 0x20..0x28 bit 4) */
static uint16_t opll_anchor[9];     /* (block<<9 | fnum) at the last trigger */
static uint8_t  opll_rmode;         /* rhythm mode (reg 0x0E bit 5) */
static uint8_t  opll_rhy;           /* previous drum bits, 0 when rhythm mode is off */

/* where each drum's volume lives: HH=0x37 hi, CYM=0x38 lo, TOM=0x38 hi, SD=0x37 lo, BD=0x36 lo */
static const uint8_t drum_reg  [5] = { 7, 8, 8, 7, 6 };       /* index into opll_r3[] */
static const uint8_t drum_shift[5] = { 4, 0, 4, 0, 0 };

static uint8_t opll_level(uint8_t v)                           /* volume 0 (loudest) .. 15 -> 255 .. 0 */
{
    uint8_t n = 15 - (v & 15);
    return (n << 4) | n;
}

static uint8_t note_changed(uint16_t anchor, uint16_t now)
{
    uint16_t a = anchor & 0x1FF, n = now & 0x1FF, d;
    if ((anchor ^ now) & 0x0E00) return 1;                     /* block changed */
    d = (n > a) ? n - a : a - n;
    return d > (a >> 5);                                       /* more than ~half a semitone */
}

void vis_opll(uint8_t reg, uint8_t val)
{
    uint8_t ch, key, slot, rm, rb, bit, k;
    uint16_t pitch;

    if (reg < 0x0E) return;                                    /* user instrument, test */

    if (reg == 0x0E) {                                         /* rhythm mode + drum key-on */
        rm = (val & 0x20) ? 1 : 0;
        rb = rm ? (val & 0x1F) : 0;
        if (rm && !opll_rmode) {                               /* entering rhythm: ch 6..8 stop being melodic */
            for (k = 6; k < 9; k++) { vis_release(VIS_OPLL_BASE + k); opll_key[k] = 0; }
        }
        for (k = 0, bit = 1; k < 5; k++, bit <<= 1) {
            if ((rb & bit) && !(opll_rhy & bit))
                vis_trigger(VIS_OPLL_RHY_BASE + k, opll_level(opll_r3[drum_reg[k]] >> drum_shift[k]));
            else if (!(rb & bit) && (opll_rhy & bit))
                vis_release(VIS_OPLL_RHY_BASE + k);
        }
        opll_rmode = rm;
        opll_rhy   = rb;
        return;
    }

    if (reg < 0x10) return;                                    /* 0x0F */

    if (reg < 0x20) {                                          /* F-number low byte */
        if (reg <= 0x18) opll_fn[reg - 0x10] = val;
        return;
    }

    if (reg < 0x30) {                                          /* block / F-number bit 8 / key-on */
        if (reg <= 0x28) {
            ch    = reg - 0x20;
            key   = val & 0x10;
            pitch = ((uint16_t)(val & 0x0F) << 8) | opll_fn[ch];
            if (!(opll_rmode && ch >= 6)) {                    /* ch 6..8 are drums in rhythm mode */
                slot = VIS_OPLL_BASE + ch;
                if (key) {
                    if (!opll_key[ch] || note_changed(opll_anchor[ch], pitch)) {
                        vis_trigger(slot, opll_level(opll_r3[ch]));
                        opll_anchor[ch] = pitch;
                    }
                } else if (opll_key[ch]) {
                    vis_release(slot);
                }
            }
            opll_key[ch] = key;
        }
        return;
    }

    if (reg <= 0x38) opll_r3[reg - 0x30] = val;                /* instrument / volume shadow */
}

void vis_opll_reset(void)                                      /* call from vis_hook_reset() */
{
    uint8_t i;
    for (i = 0; i < 9; i++) opll_fn[i] = opll_r3[i] = opll_key[i] = 0;
    for (i = 0; i < 9; i++) opll_anchor[i] = 0;
    opll_rmode = opll_rhy = 0;
}
