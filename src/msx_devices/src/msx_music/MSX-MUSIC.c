/*
 * MSX-MUSIC.c - Driver for the MSX-MUSIC standard.
 *
 * MSX-MUSIC is a standard for MSX featuring a Yamaha YM2413 (OPLL) FM chip.
 */

#include "msx_devices_availability.h"

#include "opll.h"
#include "vis_hooks.h"

#include "msx_music/MSX-MUSIC.h"
#include "MSX-MUSIC_internal.h"

/* ------------------------------------------------------------------ */
/* Write to a MSX-MUSIC register.                                     */
/* ------------------------------------------------------------------ */
void msx_music_write_register_internal(const uint8_t reg, const uint8_t value)
{
  msx_music_address_port = reg;
  __asm
    ex (sp), hl
    ex (sp), hl
  __endasm;
  msx_music_data_port = value;
  __asm
    ex (sp), hl
    ex (sp), hl
  __endasm;
}

void msx_music_write_register(const uint8_t reg, const uint8_t value)
{
  if (g_msx_devices_availability.msx_music_available)
  {
    VIS_OPLL(reg, value);
    msx_music_write_register_internal(reg, value);
  }
}
