/* vis_core.h - internal interfaces between the resident part (vis_ctl.c) and the page-1 part. */
#ifndef __VIS_CORE_H
#define __VIS_CORE_H

#include "vis.h"

uint8_t vis_core_init (const vis_group_t *g, uint8_t n, uint8_t top_row);
void    vis_core_reset(void);
void    vis_core_tick (void);
void    vis_core_off  (void);
void    vis_replay    (void);                  /* replay + empty the log */

#endif /* __VIS_CORE_H */