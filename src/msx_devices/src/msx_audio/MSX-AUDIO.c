/*
 * MSX-AUDIO.c - Driver for the MSX-AUDIO standard.
 *
 * MSX-AUDIO is a standard for MSX featuring a Yamaha Y8950 (OPL1) FM chip and ADPCM sample support.
 *
 * Register write timing
 * ---------------------
 * The Y8950 has no "ready for write" flag. The required delays after each
 * register access (and the choice between the turbo R system timer and plain
 * Z80 delays) are handled in msx_audio_io.c on top of the generic io_timing
 * module. This file only uses msx_audio_write_register_internal() and
 * msx_audio_read_register_internal().
 */

#include "msx_devices_availability.h"

#include "opl.h"
#include "opl_timer.h"

#include "vis_hooks.h"

#include "msx_audio/MSX-AUDIO.h"
#include "MSX-AUDIO_io.h"

/* All timers and the buffer ready flag masked. */
#define MSX_AUDIO_DEFAULT_TIMER_CONTROL                                                            \
  (OPL_TIMER1_MASK | OPL_TIMER2_MASK | OPL_MASK_EDS_BIT | OPL_MASKBUF_RDY)

/* Preserve the running timer configuration when resetting its flags. */
static uint8_t g_msx_audio_timer_control = MSX_AUDIO_DEFAULT_TIMER_CONTROL;

/* Interrupt state saved by msx_audio_irq_save(). Not static: it is used from asm. */
uint8_t g_msx_audio_saved_iff;

/* ------------------------------------------------------------------ */
/* Interrupt state helpers: restore the previous state instead of     */
/* unconditionally enabling interrupts.                               */
/* ------------------------------------------------------------------ */
static void msx_audio_irq_save(void) __naked
{
  // clang-format off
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
  // clang-format on
}

static void msx_audio_irq_restore(void) __naked
{
  // clang-format off
  __asm
    ld a,(_g_msx_audio_saved_iff)
    or a
    ret z
    ei
    ret
  __endasm;
  // clang-format on
}

/* ------------------------------------------------------------------ */
/* Reset timer flags.                                                 */
/* ------------------------------------------------------------------ */
void msx_audio_reset_timer_flag(void)
{
  if (g_msx_devices_availability.msx_audio_available)
  {
    msx_audio_write_register_internal(OPL_REG_TIMER_CONTROL,
                                      g_msx_audio_timer_control | OPL_IRQ_RESET);
  }
}

/* ------------------------------------------------------------------ */
/* Configure the MSX-AUDIO timer to fire at the given frequency.      */
/* ------------------------------------------------------------------ */
void msx_audio_set_timer(const uint16_t deci_hz)
{
  uint8_t reg, value, control;

  if (!g_msx_devices_availability.msx_audio_available)
  {
    return;
  }

  if (deci_hz == 0)
  {
    msx_audio_stop_timer();
    return;
  }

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
  if (g_msx_devices_availability.msx_audio_available)
  {
    g_msx_audio_timer_control = MSX_AUDIO_DEFAULT_TIMER_CONTROL;
    msx_audio_write_register_internal(OPL_REG_TIMER_CONTROL, g_msx_audio_timer_control);
    msx_audio_reset_timer_flag();
  }
}

/* ------------------------------------------------------------------ */
/* Read the MSX-AUDIO status register.                                */
/* ------------------------------------------------------------------ */
uint8_t msx_audio_read_status_register(void)
{
  if (!g_msx_devices_availability.msx_audio_available)
  {
    return 0;
  }

  msx_audio_io_settle();
  return msx_audio_status_port;
}

/* ------------------------------------------------------------------ */
/* Write FM register array                                            */
/* Writes to addresses below OPL_REG_AM_VIB are ignored, except the   */
/* keyboard split register.                                           */
/* ------------------------------------------------------------------ */
void msx_audio_write_fm_register(const uint8_t reg, const uint8_t value)
{
  if (!g_msx_devices_availability.msx_audio_available)
  {
    return;
  }

  if (reg < OPL_REG_AM_VIB && reg != OPL_REG_KBD_SPLIT) return;

  VIS_OPL0(reg, value);

  msx_audio_write_register_internal(reg, value);
}

uint8_t msx_audio_read_fm_register(const uint8_t reg)
{
  if (!g_msx_devices_availability.msx_audio_available)
  {
    return 0;
  }

  return msx_audio_read_register_internal(reg);
}

/* ------------------------------------------------------------------ */
/* ADPCM register write — controls sample playback parameters.        */
/* ------------------------------------------------------------------ */
void msx_audio_write_adpcm(const uint8_t reg, const uint8_t value)
{
  if (g_msx_devices_availability.msx_audio_available)
  {
    VIS_ADPCM(reg, value);
    msx_audio_write_register_internal(reg, value);
  }
}

/* ------------------------------------------------------------------ */
/* Wait for the ADPCM data buffer to be ready for the next byte.      */
/* Bounded so a missing or stuck chip can't hang the player.          */
/* ------------------------------------------------------------------ */
static uint8_t msx_audio_wait_buffer_ready(void)
{
  uint16_t timeout = 0xFFFF;

  /* The chip only updates BUF_RDY after the data write delay has passed. */
  msx_audio_io_settle();

  while (!(msx_audio_status_port & OPL_STATUS_BUF_RDY_BIT))
  {
    if (--timeout == 0)
    {
      return 0;
    }
  }

  return 1;
}

/* ------------------------------------------------------------------ */
/* Write 'size' bytes of ADPCM sample data into the MSX-AUDIO sample  */
/* memory.                                                            */
/* ------------------------------------------------------------------ */
void msx_audio_write_adpcm_data(const uint8_t *const data, const uint16_t size)
{
  if (!g_msx_devices_availability.msx_audio_available)
  {
    return;
  }

  msx_audio_irq_save();

  /* The buffer ready flag is only visible in the status register while it is unmasked. */
  /* Keep the rest of the running timer configuration as it is.                         */
  msx_audio_write_register_internal(OPL_REG_TIMER_CONTROL,
                                    g_msx_audio_timer_control & (uint8_t) ~OPL_MASKBUF_RDY);

  for (uint16_t i = 0; i < size; i++)
  {
    msx_audio_write_register_internal(OPL_ADPCM_DATA, data[i]);

    if (!msx_audio_wait_buffer_ready())
    {
      break;
    }

    msx_audio_write_register_internal(OPL_REG_TIMER_CONTROL, OPL_IRQ_RESET);
  }

  /* Restore the timer configuration, mask the buffer ready flag again and clear pending flags. */
  msx_audio_write_register_internal(OPL_REG_TIMER_CONTROL, g_msx_audio_timer_control);
  msx_audio_reset_timer_flag();

  msx_audio_irq_restore();
}