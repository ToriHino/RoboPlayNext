/* vis_layout.h - builds the visualizer bar layout from the player's declared audio types */
#ifndef __VIS_LAYOUT_H
#define __VIS_LAYOUT_H

#include <stdint.h>

#include "visualizer.h"
#include "player_host_audio_types.h"
#include "player_interface.h"

/* Chip bit index for vis_add_group(): matches the VIS_*_BASE order in vis.h
 * (OPL, OPLL, OPM, OPL4W, PSG, SCC, SAA, SID, ADPCM) and the VIS_M_* mask bits. */
enum {
    VIS_LBL_OPL,
    VIS_LBL_OPLL,
    VIS_LBL_OPM,
    VIS_LBL_OPL4W,
    VIS_LBL_PSG,
    VIS_LBL_SCC,
    VIS_LBL_SAA,
    VIS_LBL_SID,
    VIS_LBL_ADPCM,
    VIS_LBL_MIDI
};

/* Fills `layout` with one vis_group_t per active audio backend and returns the group count.
 * 0 = nothing to show (the caller may skip vis_init()).  Side effect: ORs the matching chip
 * bits into vis_log_mask so only the chips that are on screen get logged. */
uint8_t vis_build_layout(vis_group_t *layout);

#endif /* __VIS_LAYOUT_H */