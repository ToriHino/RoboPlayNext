
#pragma codeseg CODE_PAGE_1

#include "visualizer.h"
#include "vis_hooks.h"

#define VIS_OPM_NOTE_STEP  2     /* retrigger when the note moved at least this many semitones */

static uint8_t opm_tl    [32];   /* TL shadow, regs 0x60..0x7F:  index = slot*8 + ch  */
static uint8_t opm_alg   [8];    /* connection (algorithm) per channel, reg 0x20+ch bits 2:0 */
static uint8_t opm_kc    [8];    /* key code per channel, reg 0x28+ch */
static uint8_t opm_key   [8];    /* carrier(s) currently keyed on */
static uint8_t opm_anchor[8];    /* semitone number at the last trigger */

/* Carrier slots per algorithm.  Slot order in registers and in KON bits 3..6 is
   M1, M2, C1, C2 (= OP1, OP3, OP2, OP4):  bit0 = M1, bit1 = M2, bit2 = C1, bit3 = C2 */
static const uint8_t car_mask[8] = { 0x08, 0x08, 0x08, 0x08, 0x0C, 0x0E, 0x0E, 0x0F };

#define OPM_LEVEL(tl)  ((uint8_t)((127 - (tl)) << 1))          /* TL 0..127 -> 254..0 */

static uint8_t opm_level(uint8_t ch)                           /* loudest carrier wins */
{
    uint8_t m = car_mask[opm_alg[ch]], s, best = 127;
    for (s = 0; s < 4; s++)
        if ((m & (1 << s)) && opm_tl[(s << 3) | ch] < best) best = opm_tl[(s << 3) | ch];
    return OPM_LEVEL(best);
}

static uint8_t opm_semi(uint8_t kc)                            /* KC -> linear semitone number */
{
    uint8_t n = kc & 15;
    return ((kc >> 4) & 7) * 12 + n - (n >> 2);                /* note codes skip 3, 7, 11 */
}

void vis_opm(uint8_t reg, uint8_t val)
{
    uint8_t ch, on, s, a, d;

    if (reg >= 0x60) {                                         /* TL */
        if (reg <= 0x7F) opm_tl[reg - 0x60] = val & 0x7F;
        return;
    }
    if (reg >= 0x28) {                                         /* KC (0x30..0x5F: ignored) */
        if (reg <= 0x2F) {
            ch = reg - 0x28;
            opm_kc[ch] = val;
            if (opm_key[ch]) {                                 /* note change with key held */
                s = opm_semi(val); a = opm_anchor[ch];
                d = (s > a) ? s - a : a - s;
                if (d >= VIS_OPM_NOTE_STEP) {
                    vis_trigger(VIS_OPM_BASE + ch, opm_level(ch));
                    opm_anchor[ch] = s;
                }
            }
        }
        return;
    }
    if (reg >= 0x20) {                                         /* RL / FB / CON: here reg is 0x20..0x27 */
        opm_alg[reg - 0x20] = val & 7;                         /* (no upper-bound test: it would be provably */
        return;                                                /*  redundant and trips an SDCC optimizer error) */
    }
    if (reg == 0x08) {                                         /* key on / off */
        ch = val & 7;
        on = ((val >> 3) & car_mask[opm_alg[ch]]) != 0;        /* any carrier keyed */
        if (on) {
            if (!opm_key[ch]) {
                vis_trigger(VIS_OPM_BASE + ch, opm_level(ch));
                opm_anchor[ch] = opm_semi(opm_kc[ch]);
            }
        } else if (opm_key[ch]) {
            vis_release(VIS_OPM_BASE + ch);
        }
        opm_key[ch] = on;
    }
}

void vis_opm_reset(void)                                       /* call from vis_hook_reset() */
{
    uint8_t i;
    for (i = 0; i < 32; i++) opm_tl[i] = 0;
    for (i = 0; i < 8; i++)  opm_alg[i] = opm_kc[i] = opm_key[i] = opm_anchor[i] = 0;
}
