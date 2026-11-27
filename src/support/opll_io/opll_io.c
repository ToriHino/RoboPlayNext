/*
 * YM2413 (OPLL / MSX-MUSIC) register writes with correct timing.
 *
 * Chip requirement (3.58 MHz clock cycles):
 *   after write to #7C (index): 12 cycles  =  3.36 us
 *   after write to #7D (data) : 84 cycles  = 23.52 us
 *
 * - MSX turbo R (MSXVER >= 3): use the S1990 system timer (port #E6,
 *   one tick = 1/(3.579545 MHz / 14) = 3.911 us). This works in both
 *   Z80 and R800 mode and is independent of instruction timing.
 *   The data-write delay is "lazy": we timestamp the write and only wait
 *   if the next access comes too early, so useful work overlaps the delay.
 * - Everything else: fixed Z80 delays (3.58 MHz assumed).
 *
 * Tick counts include +1 for timer granularity: a difference of d ticks
 * guarantees only (d-1) * 3.911 us has elapsed.
 *   3.36 us  / 3.911 = 0.86 -> 1, +1 = 2
 *   23.52 us / 3.911 = 6.01 -> 7, +1 = 8
 */

#include <stdint.h>
#include "opll_io.h"

__sfr __at 0x7C OPLL_INDEX;
__sfr __at 0x7D OPLL_DATA;
__sfr __at 0xE6 S1990_TIMER;   /* read: low byte of free-running counter */

#define TICKS_AFTER_INDEX 2
#define TICKS_AFTER_DATA  8

static uint8_t use_timer;      /* 1 on turbo R */
static uint8_t last_tick;      /* timer value right after last OUT */
static uint8_t min_ticks;      /* ticks required since that OUT */
static uint8_t msxver;

/* Read MSXVER (#002D in main ROM) via RDSLT; page 0 may be RAM under DOS. */
static void read_msxver(void)
{
    __asm
        ld   a,i               ; save IFF2 in P/V
        jp   pe,1$
        ld   a,i               ; re-read (NMOS Z80 bug)
    1$:
        push af
        ld   a,(#0xFCC1)       ; EXPTBL: main ROM slot
        ld   hl,#0x002D        ; MSXVER
        call #0x000C           ; RDSLT (returns with interrupts disabled)
        ld   (_msxver),a
        pop  af
        jp   po,2$             ; interrupts were off: leave them off
        ei
    2$:
    __endasm;
}

void opll_io_init(void)
{
    read_msxver();
    use_timer = (msxver >= 3);
    last_tick = 0;
    min_ticks = 0;
}

/* Non-turbo-R delays. The call/ret overhead alone is ~29 T-states, which
   already covers the 12-cycle index delay. Data delay: call/ret + loop. */
static void delay_index(void) __naked
{
    __asm
        ret
    __endasm;
}

static void delay_data(void) __naked
{
    __asm
        ld   b,#6              ; ~6*14 T (incl. MSX M1 wait) + call/ret
    1$:
        djnz 1$
        ret
    __endasm;
}

static void wait_ticks(void)
{
    while ((uint8_t)(S1990_TIMER - last_tick) < min_ticks) { }
}

void opll_write(uint8_t reg, uint8_t val)
{
    if (use_timer) {
        wait_ticks();                  /* previous data write settled */
        OPLL_INDEX = reg;
        last_tick = S1990_TIMER;
        min_ticks = TICKS_AFTER_INDEX;

        wait_ticks();
        OPLL_DATA = val;
        last_tick = S1990_TIMER;
        min_ticks = TICKS_AFTER_DATA;  /* paid lazily by the next write */
    } else {
        OPLL_INDEX = reg;
        delay_index();
        OPLL_DATA = val;
        delay_data();
    }
}
