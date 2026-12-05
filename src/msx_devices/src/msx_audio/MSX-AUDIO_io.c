/*
 * msx_audio_io.c - Y8950 (MSX-AUDIO) register access with correct timing.
 *
 * The Y8950 has no "ready for write" flag for its registers. Minimum delays
 * (3.58 MHz clock cycles):
 *   after the address write: 12 cycles = 3.36 us
 *   after the data write:    84 cycles = 23.52 us
 *
 * The delay mechanism (S1990 timer on turbo R, Z80 loops elsewhere) lives in
 * io_timing.c. This file only holds the chip numbers and the access
 * sequences. Do not poll the BSY bit here.
 *
 * All accesses to the chip must come from one context (see io_timing.h).
 */
 
#include <stdint.h>
 
#include "io_timing.h"
 
#include "msx_audio/MSX-AUDIO.h"  /* msx_audio_address_port / _data_port */
#include "MSX-AUDIO_io.h"
 
#define MSX_AUDIO_NS_AFTER_ADDRESS 3360UL
#define MSX_AUDIO_NS_AFTER_DATA    23520UL
 
#define MSX_AUDIO_TICKS_AFTER_ADDRESS IO_TICKS_FROM_NS(MSX_AUDIO_NS_AFTER_ADDRESS) /* 2 */
#define MSX_AUDIO_TICKS_AFTER_DATA    IO_TICKS_FROM_NS(MSX_AUDIO_NS_AFTER_DATA)    /* 8 */
 
/* Z80 mode: loops of io_z80_delay(). The call overhead alone (~30 T) covers
   the address delay; the data delay needs the loop on top. */
#define MSX_AUDIO_Z80_LOOPS_AFTER_ADDRESS 0
#define MSX_AUDIO_Z80_LOOPS_AFTER_DATA    6
 
static IO_DELAY g_msx_audio_delay;
 
/* Must be called (from msx_audio_present) before any other access.
   Safe to call more than once. */
void msx_audio_io_init(void)
{
  io_timing_init();
  io_delay_reset(&g_msx_audio_delay);
}
 
void msx_audio_io_settle(void)
{
  if (io_timing_has_timer())
  {
    io_delay_wait(&g_msx_audio_delay);
  }
}
 
void msx_audio_write_register_internal(const uint8_t reg, const uint8_t value)
{
  if (io_timing_has_timer())
  {
    io_delay_wait(&g_msx_audio_delay);          /* previous write settled */
    msx_audio_address_port = reg;
    io_delay_start(&g_msx_audio_delay, MSX_AUDIO_TICKS_AFTER_ADDRESS);
 
    io_delay_wait(&g_msx_audio_delay);
    msx_audio_data_port = value;
    io_delay_start(&g_msx_audio_delay, MSX_AUDIO_TICKS_AFTER_DATA);  /* paid lazily */
  }
  else
  {
    msx_audio_address_port = reg;
    io_z80_delay(MSX_AUDIO_Z80_LOOPS_AFTER_ADDRESS);
    msx_audio_data_port = value;
    io_z80_delay(MSX_AUDIO_Z80_LOOPS_AFTER_DATA);
  }
}
 
uint8_t msx_audio_read_register_internal(const uint8_t reg)
{
  if (io_timing_has_timer())
  {
    io_delay_wait(&g_msx_audio_delay);          /* pending data delay first */
    msx_audio_address_port = reg;
    io_delay_start(&g_msx_audio_delay, MSX_AUDIO_TICKS_AFTER_ADDRESS);
    io_delay_wait(&g_msx_audio_delay);
  }
  else
  {
    msx_audio_address_port = reg;
    io_z80_delay(MSX_AUDIO_Z80_LOOPS_AFTER_ADDRESS);
  }
 
  return msx_audio_data_port;
}
 