/* MSX-AUDIO ADPCM activity hook */

#pragma codeseg CODE_PAGE_1

#include "visualizer.h"
#include "vis_hooks.h"
#include "opl.h"

void vis_adpcm(uint8_t reg, uint8_t val)
{
    if (reg != OPL_ADPCM_CONTROL) return;

    if (val & OPL_ADPCM_START_BIT)
        vis_trigger(VIS_ADPCM_BASE, 255);
    else
        vis_release(VIS_ADPCM_BASE);
}
