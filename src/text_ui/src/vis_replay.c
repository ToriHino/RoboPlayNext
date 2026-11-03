/* vis_replay.c - replays the write log through the chip hooks */

 #pragma codeseg CODE_PAGE_1

 #include "vis_core.h"
#include "vis_log.h"
#include "vis_hooks.h"

void vis_replay(void)
{
    const uint8_t *p   = vis_log_buf;
    const uint8_t *end = vis_log_wp;
    uint8_t tag, reg, val;

    while (p != end) {                          /* strictly in write order: key-off/key-on pairs stay intact */
        tag = *p++; reg = *p++; val = *p++;
        switch (tag) {
        case VIS_T_OPL0:  vis_opl  (0, reg, val); break;
        case VIS_T_OPL1:  vis_opl  (1, reg, val); break;
        case VIS_T_OPLL:  vis_opll (reg, val);    break;
        case VIS_T_OPM:   vis_opm  (reg, val);    break;
        case VIS_T_OPL4W: vis_opl4w(reg, val);    break;
        case VIS_T_PSG0:  vis_psg  (0, reg, val); break;
        case VIS_T_PSG1:  vis_psg  (1, reg, val); break;
        case VIS_T_SCC:   vis_scc  (reg, val);    break;   /* reg already in SCC offsets (SCC+ is converted when logged) */
        case VIS_T_SAA0:  vis_saa  (0, reg, val); break;
        case VIS_T_SAA1:  vis_saa  (1, reg, val); break;
        case VIS_T_SID:   vis_sid  (reg, val);       break;
        case VIS_T_ADPCM: vis_adpcm(reg, val);       break;
        default: break;
        }
    }
    vis_log_wp = vis_log_buf;
}
