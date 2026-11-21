#ifndef __OPL_TIMER_H
#define __OPL_TIMER_H

#include <stdint.h>

/* Rate is in 0.1 Hz units and must be > 0. Above 50 Hz timer 1 (80 us) is used,
   otherwise timer 2 (320 us). Returns the timer register, the value to load into it
   and the value for the timer control register. */
void opl_timer_config(uint16_t deci_hz, uint8_t *reg, uint8_t *value, uint8_t *control);

#endif /* __OPL_TIMER_H */