/* 
 * MSX-AUDIO.c - Driver for the MSX-AUDIO standard.
 *
 * MSX-AUDIO is a standard for MSX featuring a Yamaha Y8950 (OPL1) FM chip and ADPCM sample support.
 */

#include "msx_devices_availability.h"

#include "opl.h"
#include "opl_timer.h"

#include "vis_hooks.h"

#include "msx_audio/MSX-AUDIO.h"
#include "MSX-AUDIO_internal.h"

/* Preserve the running timer configuration when resetting its flags. */
static uint8_t g_msx_audio_timer_control;

/* ------------------------------------------------------------------ */
static void msx_audio_wait_until_ready(void)
{
  while (msx_audio_status_port & OPL_STATUS_BUSY_BIT)
  {
  }
}

/* Internal helper function to write a value to any MSX-AUDIO         */ 
/* register. This function waits for the device to be ready before    */
/* writing the value.                                                 */
/* ------------------------------------------------------------------ */
void msx_audio_write_register_internal(const uint8_t reg, const uint8_t value)
{
  msx_audio_wait_until_ready();
  msx_audio_address_port = reg;
  msx_audio_wait_until_ready();
  msx_audio_data_port = value;
  msx_audio_wait_until_ready();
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
    g_msx_audio_timer_control = OPL_TIMER1_MASK | OPL_TIMER2_MASK |
                                OPL_MASK_EDS_BIT | OPL_MASKBUF_RDY;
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

  msx_audio_address_port = reg;
  return msx_audio_data_port;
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
/* Write 'size' bytes of ADPCM sample data into the MSX-AUDIO sample  */
/* memory.                                                            */
/* ------------------------------------------------------------------ */
void msx_audio_write_adpcm_data(const uint8_t *const data, const uint16_t size)
{
  if (!g_msx_devices_availability.msx_audio_available)
  {
    return;
  }

  __asm__("di");
  msx_audio_write_register_internal(OPL_REG_TIMER_CONTROL, OPL_MASK_EDS_BIT | OPL_TIMER2_MASK | OPL_TIMER1_MASK);
  for(uint16_t i = 0; i < size; i++)
  {
    while(!(msx_audio_read_status_register() & OPL_STATUS_BUF_RDY_BIT));
    msx_audio_write_register_internal(OPL_ADPCM_DATA, data[i]);
  }
  msx_audio_write_register_internal(OPL_REG_TIMER_CONTROL, OPL_MASK_EDS_BIT | OPL_TIMER2_MASK | OPL_TIMER1_MASK | OPL_MASKBUF_RDY);
  __asm__("ei");
}
