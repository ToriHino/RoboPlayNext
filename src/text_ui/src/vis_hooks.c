/* vis_hooks.c - reset dispatcher: clears the shadow state of every chip hook */

#pragma codeseg CODE_PAGE_1

#include "visualizer.h"
#include "vis_hooks.h"

/* called from vis_reset(): clears every chip's shadow state */
void vis_hook_reset(void)
{
    vis_opl_reset();
    vis_opm_reset();
    vis_opll_reset();
    vis_scc_reset();
    vis_psg_reset();
    vis_opl4w_reset();
    vis_saa_reset();
    vis_sid_reset();
}
