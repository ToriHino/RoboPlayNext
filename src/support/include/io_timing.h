/*
 * io_timing.h - Generic post-write delays for chips without a busy/ready flag
 *
 * Two mechanisms, selected once at init:
 *
 *  - turbo R (MSXVER >= 3): the S1990 system timer (port #E6, one tick =
 *    3.911 us) is independent of CPU mode. Delays are "lazy": a write is
 *    timestamped with the delay it requires and the wait only happens when
 *    the next access to the same chip comes too early.
 *
 *  - everything else: eager, instruction based Z80 delays (3.58 MHz assumed).
 *
 * Rules
 * -----
 *  - One IO_DELAY per chip. Never share one between chips.
 *  - All accesses to one chip must come from one context (main loop OR
 *    interrupt), or must be guarded by the caller; IO_DELAY is not reentrant.
 */

#ifndef __IO_TIMING_H
#define __IO_TIMING_H

#include <stdint.h>
#include <stdbool.h>

/* One tick of the S1990 timer in nanoseconds (14 / 3.579545 MHz). */
#define IO_TICK_NS 3911UL

/*
 * Convert a minimum delay in nanoseconds to timer ticks.
 * A difference of d ticks only guarantees (d - 1) full tick periods,
 * hence the +1:  ticks = ceil(ns / 3911) + 1.
 *   3360 ns  -> 2        23520 ns -> 8
 * Evaluated at compile time for constant arguments. Max 255 ticks.
 */
#define IO_TICKS_FROM_NS(ns) \
  ((uint8_t)((((ns) + IO_TICK_NS - 1UL) / IO_TICK_NS) + 1UL))

/* Per-chip delay state (timer mode only). */
typedef struct
{
  uint8_t stamp;  /* timer value right after the last write */
  uint8_t ticks;  /* ticks that must have passed since 'stamp'; 0 = none pending */
} IO_DELAY;

/* Detect the machine type. Safe to call more than once. */
void io_timing_init(void);

/* True when the S1990 timer is in use (turbo R). */
bool io_timing_has_timer(void);

/* Clear pending delay state of a chip. */
void io_delay_reset(IO_DELAY *delay);

/* Timer mode: block until the pending delay of this chip has elapsed. */
void io_delay_wait(IO_DELAY *delay);

/* Timer mode: record that a write just happened which needs 'ticks'. */
void io_delay_start(IO_DELAY *delay, uint8_t ticks);

/*
 * Z80 mode: busy wait of 'loops' DJNZ iterations plus call overhead.
 * Each iteration is 13 T-states + 1 MSX M1 wait state = ~14 T = ~3.9 us
 * at 3.58 MHz; the call/ret overhead (~30 T) comes on top. loops == 0 gives
 * only the call overhead. Timings err on the long side on purpose.
 */
void io_z80_delay(uint8_t loops);

#endif /* __IO_TIMING_H */
