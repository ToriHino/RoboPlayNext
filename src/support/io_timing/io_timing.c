/*
 * io_timing.c - Generic post-write delays, see io_timing.h
 */

#include "io_timing.h"

__sfr __at 0xE6 S1990_TIMER; /* read: low byte of free-running counter */

static uint8_t g_io_msxver      = 0;
static uint8_t g_io_use_timer   = 0;
static uint8_t g_io_initialized = 0;

/* Read MSXVER (#002D in main ROM) via RDSLT; page 0 may be RAM under DOS. */
static void read_msxver(void)
{
  // clang-format off
  __asm
    ld   a,i               ; save IFF2 in P/V
    jp   pe,1$
    ld   a,i               ; re-read (NMOS Z80 bug)
  1$:
    push af
    ld   a,(#0xFCC1)       ; EXPTBL: main ROM slot
    ld   hl,#0x002D        ; MSXVER
    call #0x000C           ; RDSLT (returns with interrupts disabled)
    ld   (_g_io_msxver),a
    pop  af
    jp   po,2$             ; interrupts were off: leave them off
    ei
  2$:
  __endasm;
  // clang-format on
}

void io_timing_init(void)
{
  if (g_io_initialized)
  {
    return;
  }

  read_msxver();
  g_io_use_timer   = (g_io_msxver >= 3);
  g_io_initialized = 1;
}

bool io_timing_has_timer(void)
{
  return g_io_use_timer != 0;
}

void io_delay_reset(IO_DELAY *delay)
{
  delay->stamp = 0;
  delay->ticks = 0;
}

void io_delay_wait(IO_DELAY *delay)
{
  uint8_t guard = 0;

  if (delay->ticks == 0)
  {
    return;
  }

  /* The guard only protects against a stuck timer. 256 iterations are far
     longer than the longest possible wait (255 ticks is the type limit, the
     delays used in practice are < 10 ticks) even at R800 speed. */
  while ((uint8_t) (S1990_TIMER - delay->stamp) < delay->ticks)
  {
    if (++guard == 0)
    {
      break;
    }
  }

  /* Satisfied: clearing it also avoids a spurious wait after the 8-bit
     counter has wrapped around. */
  delay->ticks = 0;
}

void io_delay_start(IO_DELAY *delay, uint8_t ticks)
{
  delay->stamp = S1990_TIMER;
  delay->ticks = ticks;
}

/* The argument arrives in A (SDCC __sdcccall(1)). Verify this against your
   SDCC version; with __sdcccall(0) the argument is on the stack instead. */
void io_z80_delay(uint8_t loops) __naked __sdcccall(1)
{
  (void) loops;
  // clang-format off
  __asm
    or   a
    ret  z
    ld   b,a
  1$:
    djnz 1$
    ret
  __endasm;
  // clang-format on
}
