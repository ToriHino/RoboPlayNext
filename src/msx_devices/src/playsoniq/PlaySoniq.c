/*
 * PlaySoniq.c - Driver for the PlaySoniq device by SuperSoniqs.
 *
 * The PlaySoniq is an expansion for MSX computers, based on the SID chip from the Commodore 64.
 * Next to that it also provides SCC and SN76489 sound chips, but those are not supported by this
 * driver.
 */

#include "msx_devices_availability.h"

#include "sid.h"
#include "vis_hooks.h"
#include "playsoniq/PlaySoniq.h"
#include "PlaySoniq_internal.h"

/* ------------------------------------------------------------------ */
/* Write a value to a SID register.                                   */
/* ------------------------------------------------------------------ */
void playsoniq_sid_write_register(const uint8_t reg, const uint8_t value)
{
  if (g_msx_devices_availability.playsoniq_available)
  {
    VIS_SID(reg, value);
    playsoniq_sid_write_register_internal(reg, value);
  }
}

/* ------------------------------------------------------------------ */
/* Read a value from a SID register.                                  */
/* ------------------------------------------------------------------ */
uint8_t playsoniq_sid_read_register(const uint8_t reg)
{
  if (!g_msx_devices_availability.playsoniq_available)
  {
    return 0;
  }

  return playsoniq_sid_read_register_internal(reg);
}

void playsoniq_sid_write_register_internal(const uint8_t reg, const uint8_t value)
{
  playsoniq_sid_register_port = reg;
  playsoniq_sid_data_port     = value;
}

uint8_t playsoniq_sid_read_register_internal(const uint8_t reg)
{
  playsoniq_sid_register_port = reg;
  return playsoniq_sid_data_port;
}