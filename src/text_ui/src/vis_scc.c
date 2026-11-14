
#pragma codeseg CODE_PAGE_1

#include "visualizer.h"
#include "vis_hooks.h"

/* SCC register offsets (relative to the 0x9800 page):
     0x80..0x89 frequency   0x8A..0x8E volume ch1..5   0x8F enable (bit n = channel n+1)
   0x90..0x9F mirror 0x80..0x8F.  For the SCC+ (0xB800 page, regs at 0xA0..0xAF) the
   wrapper subtracts 0x20 first, see below. */

static uint8_t scc_vol[5];       /* volume nibble per channel */
static uint8_t scc_en;           /* enable bits 4..0 */

static void scc_update(uint8_t ch)
{
    uint8_t v = scc_vol[ch];
    if ((scc_en & (1 << ch)) && v)
        vis_trigger(VIS_SCC_BASE + ch, (v << 4) | v);          /* follows the volume, holds */
    else
        vis_release(VIS_SCC_BASE + ch);                        /* silent: fade the bar out */
}

void vis_scc(uint8_t reg, uint8_t val)
{
    uint8_t ch;

    if (reg < 0x8A) return;                                    /* waveforms, frequency */
    if (reg >= 0xA0) return;                                   /* beyond the mirrored register block */

    reg &= 0x0F;                                               /* here: 0x80..0x9F -> mirrors repeat every 16 */
    if (reg < 0x0A) return;                                    /* frequency mirrors */

    if (reg < 0x0F) {                                          /* volume ch1..5 */
        ch = reg - 0x0A;
        scc_vol[ch] = val & 0x0F;
        scc_update(ch);
    } else {                                                   /* 0x0F: channel enable */
        scc_en = val & 0x1F;
        for (ch = 0; ch < 5; ch++) scc_update(ch);
    }
}

void vis_scc_reset(void)                                       /* call from vis_hook_reset() */
{
    uint8_t i;
    for (i = 0; i < 5; i++) scc_vol[i] = 0;
    scc_en = 0x1F;
}
