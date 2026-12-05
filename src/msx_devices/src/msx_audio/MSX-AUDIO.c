/* 
 * MSX-AUDIO.c - Driver for the MSX-AUDIO standard.
 *
 * MSX-AUDIO is a standard for MSX featuring a Yamaha Y8950 (OPL1) FM chip and ADPCM sample support.
 *
 * Register write timing
 * ---------------------
 * The Y8950 has no "ready for write" flag. The chip needs a minimum delay after each write:
 *
 *   - after the address write: 12 clocks of 3.58 MHz  (~ 3.4 us)
 *   - after the data write:    84 clocks of 3.58 MHz  (~ 23.5 us)
 *
 * On a Z80 (3.58 MHz) this is done with short instruction delays. On a
 * turbo R the R800 runs much faster, and the CPU can be switched between Z80
 * and R800 mode at any time, so instruction counting is not usable there.
 * The turbo R has a free running 3.911 us system timer (port 0xE6/0xE7)
 * that is independent of the CPU mode, which is used for the delays instead.
 */

#include "msx_devices_availability.h"

#include "opl.h"
#include "opl_timer.h"

#include "vis_hooks.h"

#include "msx_audio/MSX-AUDIO.h"
#include "MSX-AUDIO_internal.h"

/* turbo R system timer: free running, 1 tick = 3.911 us, low byte at 0xE6. */
__sfr __at 0xE6 s1990_counter_low;

#define S1990_TICKS_SHORT 2   /* >= 1 full tick period  = >= 3.9 us  (need 3.4 us)  */
#define S1990_TICKS_LONG  8   /* >= 7 full tick periods = >= 27 us   (need 23.5 us) */

/* All timers and the buffer ready flag masked. */
#define MSX_AUDIO_DEFAULT_TIMER_CONTROL \
  (OPL_TIMER1_MASK | OPL_TIMER2_MASK | OPL_MASK_EDS_BIT | OPL_MASKBUF_RDY)

/* Preserve the running timer configuration when resetting its flags. */
static uint8_t g_msx_audio_timer_control = MSX_AUDIO_DEFAULT_TIMER_CONTROL;

static uint8_t g_msx_audio_timing_detected;
static uint8_t g_msx_audio_use_s1990_timer;

/* Interrupt state saved by msx_audio_irq_save(). Not static: it is used from asm. */
uint8_t g_msx_audio_saved_iff;

/* ------------------------------------------------------------------ */
/* Interrupt state helpers: restore the previous state instead of     */
/* unconditionally enabling interrupts.                               */
/* ------------------------------------------------------------------ */
static void msx_audio_irq_save(void) __naked
{
  __asm
    ld a,i
    jp pe,1$
    ld a,i              ; read twice: works around the NMOS Z80 'ld a,i' bug
  1$:
    di
    ld a,#0
    jp po,2$
    inc a
  2$:
    ld (_g_msx_audio_saved_iff),a
    ret
  __endasm;
}

static void msx_audio_irq_restore(void) __naked
{
  __asm
    ld a,(_g_msx_audio_saved_iff)
    or a
    ret z
    ei
    ret
  __endasm;
}

/* ------------------------------------------------------------------ */
/* Plain Z80 delays (3.58 MHz).                                       */
/* ------------------------------------------------------------------ */
static void msx_audio_z80_delay_short(void) __naked
{
  __asm
    nop
    ret
  __endasm;
}

static void msx_audio_z80_delay_long(void) __naked
{
  __asm
    push bc
    ld b,#5
  1$:
    djnz 1$
    pop bc
    ret
  __endasm;
}

/* ------------------------------------------------------------------ */
/* turbo R delay using the system timer.                              */
/* Waiting until the counter advanced by N guarantees at least N-1    */
/* full tick periods, because the starting phase is unknown.          */
/* The loop is bounded so it can never hang.                          */
/* ------------------------------------------------------------------ */
static void msx_audio_s1990_wait(const uint8_t ticks)
{
  const uint8_t start = s1990_counter_low;
  uint8_t guard = 0;

  while ((uint8_t)(s1990_counter_low - start) < ticks)
  {
    if (++guard == 0) break;
  }
}

/* ------------------------------------------------------------------ */
/* Detect the turbo R system timer: the counter must advance in every */
/* round. On other MSX computers the port reads a constant value.     */
/* ------------------------------------------------------------------ */
static void msx_audio_detect_timing(void)
{
  uint8_t previous = s1990_counter_low;
  uint8_t present = 1;

  for (uint8_t round = 0; round < 8; round++)
  {
    for (volatile uint8_t i = 0; i < 16; i++)
    {
    }

    const uint8_t now = s1990_counter_low;
    if (now == previous)
    {
      present = 0;
      break;
    }
    previous = now;
  }

  g_msx_audio_use_s1990_timer = present;
  g_msx_audio_timing_detected = 1;
}

static void msx_audio_delay_short(void)
{
  if (g_msx_audio_use_s1990_timer)
  {
    msx_audio_s1990_wait(S1990_TICKS_SHORT);
  }
  else
  {
    msx_audio_z80_delay_short();
  }
}

static void msx_audio_delay_long(void)
{
  if (g_msx_audio_use_s1990_timer)
  {
    msx_audio_s1990_wait(S1990_TICKS_LONG);
  }
  else
  {
    msx_audio_z80_delay_long();
  }
}

/* ------------------------------------------------------------------ */
/* Internal helper function to write a value to any MSX-AUDIO         */
/* register. Waits the minimum time the Y8950 requires after the      */
/* address and after the data write. Do not poll the BSY bit here.    */
/* ------------------------------------------------------------------ */
void msx_audio_write_register_internal(const uint8_t reg, const uint8_t value)
{
  if (!g_msx_audio_timing_detected)
  {
    msx_audio_detect_timing();
  }

  msx_audio_address_port = reg;
  msx_audio_delay_short();
  msx_audio_data_port = value;
  msx_audio_delay_long();
} 

/* ------------------------------------------------------------------ */
/* Reset timer flags.                                                 */
/* ------------------------------------------------------------------ */
void msx_audio_reset_timer_flag(void)
{
  msx_audio_write_register_internal(OPL_REG_TIMER_CONTROL,
                                    g_msx_audio_timer_control | OPL_IRQ_RESET);
}

/* ------------------------------------------------------------------ */
/* Configure the MSX-AUDIO timer to fire at the given frequency.      */
/* ------------------------------------------------------------------ */
void msx_audio_set_timer(const uint16_t deci_hz)
{
  uint8_t reg, value, control;
  opl_timer_config(deci_hz, &reg, &value, &control);

  g_msx_audio_timer_control = control | OPL_MASK_EDS_BIT | OPL_MASKBUF_RDY;
  msx_audio_write_register_internal(reg, value);
  msx_audio_write_register_internal(OPL_REG_TIMER_CONTROL, g_msx_audio_timer_control);

  msx_audio_reset_timer_flag();
}

/* ------------------------------------------------------------------ */
/* Stop the MSX-AUDIO timer.                                          */
/* ------------------------------------------------------------------ */
void msx_audio_stop_timer(void)
{
  g_msx_audio_timer_control = MSX_AUDIO_DEFAULT_TIMER_CONTROL;
  msx_audio_write_register_internal(OPL_REG_TIMER_CONTROL, g_msx_audio_timer_control);
  msx_audio_reset_timer_flag();
}

/* ------------------------------------------------------------------ */
/* Read the MSX-AUDIO status register.                                */
/* ------------------------------------------------------------------ */
uint8_t msx_audio_read_status_register(void)
{
  return msx_audio_status_port;
}

/* ------------------------------------------------------------------ */
/* Write FM register array                                            */
/* Writes to addresses below OPL_REG_AM_VIB are ignored, except the   */
/* keyboard split register.                                           */
/* ------------------------------------------------------------------ */
void msx_audio_write_fm_register(const uint8_t reg, const uint8_t value)
{
  if (reg < OPL_REG_AM_VIB && reg != OPL_REG_KBD_SPLIT) return;

  VIS_OPL0(reg, value);

  msx_audio_write_register_internal(reg, value);
}

/* ------------------------------------------------------------------ */
/* Read FM register array                                             */
/* ------------------------------------------------------------------ */
uint8_t msx_audio_read_fm_register(const uint8_t reg)
{
  msx_audio_address_port = reg;
  msx_audio_delay_short();
  return msx_audio_data_port;
}

/* ------------------------------------------------------------------ */
/* ADPCM register write — controls sample playback parameters.        */
/* ------------------------------------------------------------------ */
void msx_audio_write_adpcm(const uint8_t reg, const uint8_t value)
{
  VIS_ADPCM(reg, value);
  msx_audio_write_register_internal(reg, value);
}

/* ------------------------------------------------------------------ */
/* Write 'size' bytes of ADPCM sample data into the MSX-AUDIO sample  */
/* memory.                                                            */
/* ------------------------------------------------------------------ */
void msx_audio_write_adpcm_data(const uint8_t *const data, const uint16_t size)
{
  msx_audio_irq_save();

  /* The buffer ready flag is only visible in the status register while it is unmasked. */
  /* Keep the rest of the running timer configuration as it is.                         */
  msx_audio_write_register_internal(OPL_REG_TIMER_CONTROL,
                                    g_msx_audio_timer_control & (uint8_t)~OPL_MASKBUF_RDY);

  for (uint16_t i = 0; i < size; i++)
  {
    msx_audio_write_register_internal(OPL_ADPCM_DATA, data[i]);
    while (!(msx_audio_status_port & OPL_STATUS_BUF_RDY_BIT));
    msx_audio_write_register_internal(OPL_REG_TIMER_CONTROL, OPL_IRQ_RESET);
  }

  /* Restore the timer configuration, mask the buffer ready flag again and clear pending flags. */
  msx_audio_write_register_internal(OPL_REG_TIMER_CONTROL, g_msx_audio_timer_control);
  msx_audio_reset_timer_flag();

  msx_audio_irq_restore();
}