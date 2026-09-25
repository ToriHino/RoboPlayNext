/*
 * MoonSound_setup.c - Setup-only routines for MoonSound.
*
 * This code ends up in page 1 and can be swapped out
 */

#pragma codeseg CODE_PAGE_1

#include "opl.h"

#include "moonsound/MoonSound.h"

#define OPL4_DEVICE_ID 0x20
#define OPL4_WAIT while (moonsound_status_reg & 0x01)

/* ------------------------------------------------------------------ */
/* Write to a MoonSound register array 0.                             */
/* ------------------------------------------------------------------ */
static void moonsound_write_register_array_0_local(const uint8_t reg, const uint8_t value)
{
  moonsound_fm_reg_array_0 = reg;
  OPL4_WAIT;
  moonsound_fm_data_array_0 = value;
}

/* ------------------------------------------------------------------ */
/* Write to a MoonSound register array 1.                             */
/* ------------------------------------------------------------------ */
static void moonsound_write_register_array_1_local(const uint8_t reg, const uint8_t value)
{
  moonsound_fm_reg_array_1 = reg;
  OPL4_WAIT;
  moonsound_fm_data_array_1 = value;
}

/* ------------------------------------------------------------------ */
/* Write to a MoonSound wave register.                                */
/* ------------------------------------------------------------------ */
static void moonsound_write_wave_register_local(const uint8_t reg, const uint8_t value)
{
  moonsound_wave_reg = reg;
  moonsound_wave_data = value;
}

/* ------------------------------------------------------------------ */
/* Probe for a MoonSound device.                                      */
/* ------------------------------------------------------------------ */
bool moonsound_present(void)
{
  moonsound_fm_reg_array_1 = OPL_REG_MODE;
  moonsound_fm_data_array_1 = OPL_OPL4_ENABLE;

  moonsound_wave_reg = OPL_WAVE_DEVICE;
  return (moonsound_wave_data & OPL_DEVICE_ID_MASK) == OPL4_DEVICE_ID;
}

/* ------------------------------------------------------------------ */
/* Returns a string describing the MoonSound device.                  */
/* ------------------------------------------------------------------ */
const char *moonsound_description(void)
{
  return "MoonSound";
}

/* ------------------------------------------------------------------ */
/* Reset the MoonSound device to the initial state.                   */
/* ------------------------------------------------------------------ */
void moonsound_reset(void)
{
  moonsound_write_register_array_1_local(0x05, 0x03);

  moonsound_write_register_array_0_local(0x01, 0x00);
  moonsound_write_register_array_0_local(0x02, 0x00);
  moonsound_write_register_array_0_local(0x03, 0x00);
  moonsound_write_register_array_0_local(0x04, 0x00);
  moonsound_write_register_array_0_local(0x08, 0x00);

  moonsound_write_register_array_1_local(0x01, 0x00);
  moonsound_write_register_array_1_local(0x02, 0x00);
  moonsound_write_register_array_1_local(0x03, 0x00);
  moonsound_write_register_array_1_local(0x04, 0x00);
  moonsound_write_register_array_1_local(0x08, 0x00);

  for (uint8_t i = 0x14; i < 0xF6; i++)
  {
    uint8_t value = (i >= 0x60 && i < 0xA0) ? 0xFF : 0x00;
    moonsound_write_register_array_0_local(i, value);
    moonsound_write_register_array_1_local(i, value);
  }

  moonsound_write_wave_register_local(OPL_WAVE_MIXING_CONTROL_FM, 0x1B);
  moonsound_write_wave_register_local(OPL_WAVE_MIXING_CONTROL_PCM, 0x00);

  for (uint8_t i = 0; i < OPL_4_WAVE_CHANNELS; i++)
  {
    moonsound_write_wave_register_local(0x68 + i, 0x40);
  }

  moonsound_write_register_array_0_local(OPL_REG_TIMER_CONTROL, OPL_IRQ_RESET);
}
