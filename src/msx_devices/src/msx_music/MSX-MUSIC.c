/*
 * MSX-MUSIC.c - Driver for the MSX-MUSIC standard.
 *
 * MSX-MUSIC is a standard for MSX featuring a Yamaha YM2413 (OPLL) FM chip.
 */

#include "msx_devices_availability.h"

#include "opll.h"

#include "msx_music/MSX-MUSIC.h"

/* ------------------------------------------------------------------ */
/* Write to a MSX-MUSIC register.                                     */
/* ------------------------------------------------------------------ */
void msx_music_write_register(const uint8_t reg, const uint8_t value)
{
  if (!g_msx_devices_availability.msx_music_available)
  {
    return;
  }

  msx_music_address_port = reg;
  __asm__("in  a, (_msx_music_address_port)");
  __asm__("in  a, (_msx_music_address_port)");
  msx_music_data_port = value;
  __asm__("in  a, (0x9a)");
  __asm__("in  a, (0x9a)");
}

