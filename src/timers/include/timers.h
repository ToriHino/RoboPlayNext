/* timers.h - Timer abstraction that maps to underlying MSX devices
 *
 * Provides a simple API to configure and query the hardware timers used
 * to drive playback refresh ticks.
 */

#ifndef __TIMERS_H
#define __TIMERS_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
  TIMER_BACKEND_NONE,
  TIMER_BACKEND_MOONSOUND,
  TIMER_BACKEND_MSX_AUDIO,
  TIMER_BACKEND_MAKOTO,
  TIMER_BACKEND_SFG,
} TIMER_BACKEND;

/* Select the appropriate timer backend based on available MSX devices. */
TIMER_BACKEND timers_select_backend(void);

/* Configure timer to fire at the given refresh rate in Hz. */
void timers_set_refresh(uint16_t deci_hz);

// Start the hardware timers to begin generating refresh ticks. */
void timers_start(void);

/* Check if the next timer tick has occurred. */
bool timers_next_tick_occurred(void);

/* Reset any hardware timer that is running. */
void timers_reset(void);

/* Stop hardware timers. */
void timers_stop(void);

#endif /* __TIMERS_H */