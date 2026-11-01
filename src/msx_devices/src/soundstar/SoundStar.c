/*
 * SoundStar.c - Driver for the PlaySoniqs SoundStar device.
 *
 * The SoundStar is an MSX sound expansion featuring a Philips SAA1099 chip.
 */

#include "msx_devices_availability.h"

#include "saa1099.h"
#include "vis_hooks.h"
#include "soundstar/SoundStar.h"
#include "SoundStar_internal.h"

/* ------------------------------------------------------------------ */
/* Write a value to a SoundStar register.                             */
/* ------------------------------------------------------------------ */
void soundstar_write_register(uint8_t reg, uint8_t value)
{
  if (g_msx_devices_availability.soundstar_available)
  {
    VIS_SAA(0, reg, value);
    soundstar_write_register_internal(reg, value);
  }
}

/* ------------------------------------------------------------------ */
/* Read a value from a SoundStar register.                            */
/* ------------------------------------------------------------------ */
uint8_t soundstar_read_register(uint8_t reg)
{
  if (!g_msx_devices_availability.soundstar_available)
  {
    return 0;
  }

  soundstar_register_port = reg;
  return soundstar_value_port;
}

void soundstar_write_register_internal(const uint8_t reg, const uint8_t value)
{
  soundstar_register_port = reg;
  soundstar_value_port = value;
}