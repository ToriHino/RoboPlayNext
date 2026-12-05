/*
 * MSX-MUSIC_io.c - YM2413 (OPLL / MSX-MUSIC) register writes with correct timing.
 *
 * Chip requirement (3.58 MHz clock cycles):
 *   after write to #7C (index): 12 cycles  =  3.36 us
 *   after write to #7D (data) : 84 cycles  = 23.52 us
 *
 * The delay mechanism (S1990 timer on turbo R, Z80 loops elsewhere) lives in
 * io_timing.c; this file only holds the chip specific numbers and port
 * addresses.
 */
 
#include <stdint.h>
#include "io_timing.h"
#include "MSX-MUSIC_io.h"
 
__sfr __at 0x7C OPLL_INDEX;
__sfr __at 0x7D OPLL_DATA;
 
#define OPLL_NS_AFTER_INDEX 3360UL
#define OPLL_NS_AFTER_DATA  23520UL
 
#define OPLL_TICKS_AFTER_INDEX IO_TICKS_FROM_NS(OPLL_NS_AFTER_INDEX)  /* 2 */
#define OPLL_TICKS_AFTER_DATA  IO_TICKS_FROM_NS(OPLL_NS_AFTER_DATA)   /* 8 */
 
/* Z80 mode: loops of io_z80_delay(). The call overhead alone (~30 T) already
   covers the index delay. For the data delay 6 loops of ~14 T come on top. */
#define OPLL_Z80_LOOPS_AFTER_INDEX 0
#define OPLL_Z80_LOOPS_AFTER_DATA  6
 
static IO_DELAY g_opll_delay;
 
/* Must be called (from msx_music_present) before the first register write.
   Safe to call more than once. */
void msx_music_io_init(void)
{
  io_timing_init();
  io_delay_reset(&g_opll_delay);
}
 
void msx_music_write_register_internal(const uint8_t reg, const uint8_t val)
{
  if (io_timing_has_timer())
  {
    io_delay_wait(&g_opll_delay);               /* previous data write settled */
    OPLL_INDEX = reg;
    io_delay_start(&g_opll_delay, OPLL_TICKS_AFTER_INDEX);
 
    io_delay_wait(&g_opll_delay);
    OPLL_DATA = val;
    io_delay_start(&g_opll_delay, OPLL_TICKS_AFTER_DATA);  /* paid lazily */
  }
  else
  {
    OPLL_INDEX = reg;
    io_z80_delay(OPLL_Z80_LOOPS_AFTER_INDEX);
    OPLL_DATA = val;
    io_z80_delay(OPLL_Z80_LOOPS_AFTER_DATA);
  }
}
 