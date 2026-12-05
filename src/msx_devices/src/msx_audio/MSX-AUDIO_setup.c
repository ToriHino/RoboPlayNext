/*
 * MSX-AUDIO_setup.c - Setup-only routines for the MSX-AUDIO device.
 *
 */
 
#pragma codeseg CODE_PAGE_1
 
#include "opl.h"
 
#include "msx_audio/MSX-AUDIO.h"
#include "MSX-AUDIO_io.h"
 
/* ------------------------------------------------------------------ */
/* Probe for a MSX-AUDIO device.                                      */
/* ------------------------------------------------------------------ */
bool msx_audio_present(void)
{
  /* Detect the delay mechanism (S1990 timer or Z80 loops) once, before any
     register access. All later register reads and writes rely on this. */
  msx_audio_io_init();
 
  if (msx_audio_status_port & 0xF9)
  {
    return false;
  }
 
  /* Starting the ADPCM section must raise the BUSY flag, and clearing the
     control register must lower it again. Open bus or other hardware will
     not behave like this. */
  msx_audio_write_register_internal(OPL_ADPCM_CONTROL, OPL_ADPCM_START_BIT);
  msx_audio_io_settle();
  uint8_t status_1 = msx_audio_status_port & 0xF9;
 
  msx_audio_write_register_internal(OPL_ADPCM_CONTROL, 0x00);
  msx_audio_io_settle();
  uint8_t status_2 = msx_audio_status_port & 0xF9;
 
  return (status_1 & OPL_STATUS_BUSY_BIT) && (status_2 == 0x00);
}
 
/* ------------------------------------------------------------------ */
/* Reset the MSX-AUDIO device.                                        */
/* ------------------------------------------------------------------ */
void msx_audio_reset(void)
{
  msx_audio_stop_timer();
  msx_audio_write_register_internal(OPL_ADPCM_CONTROL, OPL_ADPCM_RESET_BIT);
  msx_audio_write_register_internal(OPL_REG_PERCUSSION, 0x00);
 
  for (uint8_t i = 0; i < 0x16; i++)
  {
    msx_audio_write_register_internal(OPL_REG_SUSTAIN_RELEASE + i, 0x0f);
    msx_audio_write_register_internal(OPL_REG_KSL_LEVEL + i, 0x3f);
  }
 
  for (uint8_t i = OPL_ADPCM_CONTROL; i < (OPL_REG_FEEDBACK_CONNECTION + OPL_1_FM_CHANNELS); i++)
  {
    msx_audio_write_register_internal(i, 0x00);
  }
}