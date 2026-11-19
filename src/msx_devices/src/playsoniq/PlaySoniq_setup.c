/*
 * PlaySoniq_setup.c - Setup-only routines for PlaySoniq.
 *
 */

#pragma codeseg CODE_PAGE_1

#include "sid.h"

#include "playsoniq/PlaySoniq.h"
#include "PlaySoniq_internal.h"

/* ------------------------------------------------------------------ */
/* Probe for a PlaySoniq device.                                      */
/* ------------------------------------------------------------------ */
bool playsoniq_present(void)
{
  playsoniq_sid_write_register_internal(SID_REG_VOICE1_FREQ_LO, 0xff);
  if (playsoniq_sid_read_register_internal(SID_REG_VOICE1_FREQ_LO) != 0xff)
  {
    return false;
  }

  playsoniq_sid_write_register_internal(SID_REG_VOICE1_FREQ_LO, 0x00);
  if (playsoniq_sid_read_register_internal(SID_REG_VOICE1_FREQ_LO) != 0x00)
  {
    return false;
  }

  return true;
}

/* ------------------------------------------------------------------ */
/* Reset the PlaySoniq device.                                        */
/* ------------------------------------------------------------------ */
void playsoniq_reset(void)
{
  for (uint8_t i = SID_REG_VOICE1_FREQ_LO; i < SID_REG_POT_X; i++)
  {
    playsoniq_sid_write_register_internal(i, 0x00);
  }
}