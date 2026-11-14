/* vis_layout.h - builds the visualizer bar layout from the player's declared audio types */
#ifndef __VIS_LAYOUT_H
#define __VIS_LAYOUT_H

#include <stdint.h>

#include "vis.h"
#include "player_host_audio_types.h"
#include "player_interface.h"

/* Fills `layout` with one vis_group_t per active audio backend and returns the group count.
 * 0 = nothing to show (the caller may skip vis_init()). */
uint8_t vis_build_layout(vis_group_t *layout);

#endif /* __VIS_LAYOUT_H */