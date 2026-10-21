/*
 * MSX-AUDIO_setup.c - Setup-only routines for the MSX-AUDIO device.
 *
 * This code ends up in page 1 and can be swapped out
 */

#pragma codeseg CODE_PAGE_1

#include "opl.h"

#include "msx_audio/MSX-AUDIO.h"

/* ------------------------------------------------------------------ */
/* Write to a MSX-AUDIO register.                                     */
/* ------------------------------------------------------------------ */
static void msx_audio_write_register_local(const uint8_t reg, const uint8_t value)
{
  msx_audio_address_port = reg;
  __asm__("in  a, (_msx_audio_status_port)");
  __asm__("ld  a, (hl)");
  msx_audio_data_port = value;
  __asm__("in  a, (0x9a)");
  __asm__("in  a, (0x9a)");
}

/* ------------------------------------------------------------------ */
/* Probe for a MSX-AUDIO device.                                      */
/* ------------------------------------------------------------------ */
bool msx_audio_present(void)
{
  return (msx_audio_status_port & 0xF9) == 0;

  // if (msx_audio_status_port & 0xF9)
  // {
  //   return false;
  // }

  // msx_audio_write_register_local(OPL_ADPCM_CONTROL, OPL_ADPCM_START_BIT);
  // uint8_t status_1 = msx_audio_status_port & 0xF9;
  // msx_audio_write_register_local(OPL_ADPCM_CONTROL, 0x00);
  // uint8_t status_2 = msx_audio_status_port & 0xF9;

  // return (status_1 & OPL_STATUS_BUSY_BIT) && (status_2 == 0x00);
}

/* ------------------------------------------------------------------ */
/* Returns a string describing the MSX-AUDIO device.                  */
/* ------------------------------------------------------------------ */
char *msx_audio_description(void)
{
  return "MSX-AUDIO";
}

/* ------------------------------------------------------------------ */
/* Reset the MSX-AUDIO device.                                        */
/* ------------------------------------------------------------------ */
void msx_audio_reset(void)
{
  msx_audio_write_register_local(OPL_ADPCM_CONTROL, OPL_ADPCM_RESET_BIT);
  msx_audio_write_register_local(OPL_REG_PERCUSSION, 0x00);

  for (uint8_t i = 0; i < 0x16; i++)
  {
    msx_audio_write_register_local(OPL_REG_SUSTAIN_RELEASE + i, 0x0f);
    msx_audio_write_register_local(OPL_REG_KSL_LEVEL + i, 0x3f);
  }

  for (uint8_t i = OPL_ADPCM_CONTROL; i < (OPL_REG_FEEDBACK_CONNECTION + OPL_1_FM_CHANNELS); i++)
  {
    msx_audio_write_register_local(i, 0x00);
  }
}