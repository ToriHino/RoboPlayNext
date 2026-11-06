/*
 * MoonSound.c - Driver for MoonSound by MoonSoft and compatible devices
 *
 * MoonSound is a MSX sound expansion featuring a Yamaha YMF278B (OPL4) FM/Wave chip.
 * 
 * The OPL4 exposes two interfaces:
 *   - FM synthesis: two register arrays (array 0 and array 1)
 *   - Wave playback: a separate register array
 */

#include "msx_devices_availability.h"

#include "vis_hooks.h"

#include "opl.h"
#include "moonsound/MoonSound.h"
#include "MoonSound_internal.h"

// Spin-wait until the OPL4 is ready for a new command or memory load
#define OPL4_WAIT    while(moonsound_status_reg & 0x01);
#define OPL4_WAIT_LD while(moonsound_status_reg & 0x02);

/* ------------------------------------------------------------------ */
/* Global state                                                       */
/* ------------------------------------------------------------------ */
OPL_MODE g_opl_mode = OPL_MODE_OPL4;

/* ------------------------------------------------------------------ */
/* Internal helper function to write directly to an OPL4 register in  */
/* array 0, include wait before writing data.                         */
/* ------------------------------------------------------------------ */
void moonsound_write_register_array_0_internal(const uint8_t reg, const uint8_t value)
{
  moonsound_fm_reg_array_0 = reg;

  OPL4_WAIT;
  moonsound_fm_data_array_0 = value;
}

/* ------------------------------------------------------------------ */
/* Internal helper function to write directly to an OPL4 register in  */
/* array 1, include wait before writing data.                         */
/* ------------------------------------------------------------------ */
void moonsound_write_register_array_1_internal(const uint8_t reg, const uint8_t value)
{
  moonsound_fm_reg_array_1 = reg;

  OPL4_WAIT;
  moonsound_fm_data_array_1 = value;
}

/* ------------------------------------------------------------------ */
/* Internal helper function to write directly to an OPL4 wave         */
/* register,include wait before writing data.                         */
/* ------------------------------------------------------------------ */
void moonsound_write_wave_register_internal(const uint8_t reg, const uint8_t value)
{
  moonsound_wave_reg = reg;
  OPL4_WAIT;
  moonsound_wave_data = value;
}

/* ------------------------------------------------------------------ */
/* Reset the OPL4 timer flags.                                        */
/* ------------------------------------------------------------------ */
void moonsound_reset_timer_flag(void)
{
  if (g_msx_devices_availability.moonsound_available)
  {
    moonsound_write_register_array_0_internal(OPL_REG_TIMER_CONTROL, OPL_IRQ_RESET);
  }
}

/* ------------------------------------------------------------------ */
/* Configure OPL4 timer registers to generate an IRQ at the given     */ 
/* frequency (Hz).                                                    */
/* ------------------------------------------------------------------ */
void moonsound_set_timer(const float frequency)
{
  if (!g_msx_devices_availability.moonsound_available)
  {
    return;
  }

  if (frequency <= 0.0f)
  {
    moonsound_stop_timer();
    return;
  }

  if(frequency > 50.0)
  {
    moonsound_write_register_array_0_internal(OPL_REG_TIMER1, 255 - (uint8_t)((1000.0 / frequency) / 0.08));
    moonsound_write_register_array_0_internal(OPL_REG_TIMER_CONTROL, OPL_TIMER2_MASK | OPL_TIMER1_START);
  }
  else
  {
    moonsound_write_register_array_0_internal(OPL_REG_TIMER2, 255 - (uint8_t)((1000.0 / frequency) / 0.320));
    moonsound_write_register_array_0_internal(OPL_REG_TIMER_CONTROL, OPL_TIMER1_MASK | OPL_TIMER2_START);
  }

  moonsound_reset_timer_flag();
}

/* ------------------------------------------------------------------ */
/* Stop the OPL4 timer.                                               */
/* ------------------------------------------------------------------ */
void moonsound_stop_timer(void)
{
  if (g_msx_devices_availability.moonsound_available)
  {
    moonsound_write_register_array_0_internal(OPL_REG_TIMER_CONTROL, 0);
  }
}

/* ------------------------------------------------------------------ */
// Switch the OPL4 between OPL2 / OPL3 / OPL4 / OPLL operating modes. */
/* ------------------------------------------------------------------ */
void moonsound_set_opl_mode(const OPL_MODE mode)
{
  g_opl_mode = mode;

  if (g_msx_devices_availability.moonsound_available)
  {
    moonsound_write_register_array_1_internal(OPL_REG_MODE, mode);
  }
}

/* ------------------------------------------------------------------ */
// Read the status register of the OPL4.                              */
/* ------------------------------------------------------------------ */
uint8_t moonsound_read_status_register(void)
{
  if (!g_msx_devices_availability.moonsound_available)
  {
    return 0;
  }

  return moonsound_status_reg;
}

/* ------------------------------------------------------------------ */
/* Write to FM register array 0                                       */
/* Writes to addresses below OPL_REG_AM_VIB are ignored, except the   */
/* KBD split register.                                                */
/* ------------------------------------------------------------------ */
void moonsound_write_fm_register_array_0(const uint8_t reg, const uint8_t value)
{
  if (!g_msx_devices_availability.moonsound_available)
  {
    return;
  }

  VIS_OPL0(reg, value);

  if (reg < OPL_REG_AM_VIB && reg != OPL_REG_KBD_SPLIT) return;

  moonsound_write_register_array_0_internal(reg, value);
}

/* ------------------------------------------------------------------ */
/* Read from FM register array 0.                                     */
/* ------------------------------------------------------------------ */
uint8_t moonsound_read_fm_register_array_0(const uint8_t reg)
{
  if (!g_msx_devices_availability.moonsound_available)
  {
    return 0;
  }

  moonsound_fm_reg_array_0 = reg;

  OPL4_WAIT
  return moonsound_fm_data_array_0;
}

/* ------------------------------------------------------------------ */
/* Write to FM register array 1                                       */
/* Writes to addresses below OPL_REG_AM_VIB are ignored, except the   */
/* connection-select register.                                        */ 
/* ------------------------------------------------------------------ */
void moonsound_write_fm_register_array_1(const uint8_t reg, const uint8_t value)
{
  if (!g_msx_devices_availability.moonsound_available)
  {
    return;
  }

  if (reg < OPL_REG_AM_VIB && reg != OPL_REG_CONNECTION_SELECT) return;

  VIS_OPL1(reg, value);

  moonsound_write_register_array_1_internal(reg, value);
}

/* ------------------------------------------------------------------ */
/* Read from FM register array 1.                                     */
/* ------------------------------------------------------------------ */
uint8_t moonsound_read_fm_register_array_1(const uint8_t reg)
{
  if (!g_msx_devices_availability.moonsound_available)
  {
    return 0;
  }

  moonsound_fm_reg_array_1 = reg;

  OPL4_WAIT
  return moonsound_fm_data_array_1;
}

/* ------------------------------------------------------------------ */
/* Write to a Wave register.                                          */
/* ------------------------------------------------------------------ */
void moonsound_write_wave_register(const uint8_t reg, const uint8_t value)
{
  if (g_msx_devices_availability.moonsound_available)
  {
    VIS_OPL4W(reg, value);
    moonsound_write_wave_register_internal(reg, value);
  }
}

/* ------------------------------------------------------------------ */
/* Read from a Wave register.                                         */
/* ------------------------------------------------------------------ */
uint8_t moonsound_read_wave_register(const uint8_t reg)
{
  if (!g_msx_devices_availability.moonsound_available)
  {
    return 0;
  }

  moonsound_wave_reg = reg;

  OPL4_WAIT
  return moonsound_wave_data;
}

/* ------------------------------------------------------------------ */
/* Stream 'size' bytes of sample data into OPL4 wave memory starting  */ 
/* at the current address pointer.                                    */
/* ------------------------------------------------------------------ */
void moonsound_write_wave_data(const uint8_t *const data, const uint16_t size)
{
  if (!g_msx_devices_availability.moonsound_available)
  {
    return;
  }

  moonsound_wave_reg = OPL_WAVE_MEMORY_DATA;

  OPL4_WAIT;
  for (uint16_t i = 0; i < size; i++)
  {
    moonsound_wave_data = data[i];
  }
}
