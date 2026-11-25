/*
 * MoonSound_setup.c - Detection and reset routines for MoonSound.
 *
 */

#pragma codeseg CODE_PAGE_1

#include "opl.h"
#include "moonsound/MoonSound.h"
#include "MoonSound_internal.h"

#define OPL4_DEVICE_ID   0x20
#define OPL4_DEVICE_MASK 0xE0

static void opl_delay(void)
{
  __asm__("ex (sp), ix");
  __asm__("ex (sp), ix");
}

bool moonsound_present(void)
{
  moonsound_fm_reg_array_1 = OPL_REG_MODE;
  opl_delay();
  moonsound_fm_data_array_1 = OPL_OPL4_ENABLE;
  opl_delay();
  opl_delay();

  moonsound_wave_reg = OPL_WAVE_DEVICE;
  opl_delay();
  uint8_t device_id = moonsound_wave_data;

  return (device_id & OPL4_DEVICE_MASK) == OPL4_DEVICE_ID;
}

void moonsound_reset(void)
{
  moonsound_write_register_array_1_internal(0x05, 0x03);

  moonsound_write_register_array_0_internal(0x01, 0x00);
  moonsound_write_register_array_0_internal(0x02, 0x00);
  moonsound_write_register_array_0_internal(0x03, 0x00);
  moonsound_write_register_array_0_internal(0x04, 0x00);
  moonsound_write_register_array_0_internal(0x08, 0x00);

  moonsound_write_register_array_1_internal(0x01, 0x00);
  moonsound_write_register_array_1_internal(0x02, 0x00);
  moonsound_write_register_array_1_internal(0x03, 0x00);
  moonsound_write_register_array_1_internal(0x04, 0x00);
  moonsound_write_register_array_1_internal(0x08, 0x00);

  for (uint8_t i = 0x14; i < 0xF6; i++)
  {
    uint8_t value = (i >= 0x60 && i < 0xA0) ? 0xFF : 0x00;
    moonsound_write_register_array_0_internal(i, value);
    moonsound_write_register_array_1_internal(i, value);
  }

  moonsound_write_wave_register_internal(OPL_WAVE_MIXING_CONTROL_FM, 0x1B);
  moonsound_write_wave_register_internal(OPL_WAVE_MIXING_CONTROL_PCM, 0x00);

  for (uint8_t i = 0; i < OPL_4_WAVE_CHANNELS; i++)
  {
    moonsound_write_wave_register_internal(0x68 + i, 0x40);
  }

  moonsound_write_register_array_0_internal(OPL_REG_TIMER_CONTROL, OPL_IRQ_RESET);
}
