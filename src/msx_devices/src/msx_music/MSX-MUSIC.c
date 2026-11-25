/*
 * MSX-MUSIC.c - Driver for the MSX-MUSIC standard.
 *
 * MSX-MUSIC is a standard for MSX featuring a Yamaha YM2413 (OPLL) FM chip.
 */

#include "msx_devices_availability.h"

#include "opll.h"
#include "vis_hooks.h"

#include "moonsound/MoonSound.h"
#include "msx_music/MSX-MUSIC.h"
#include "MSX-MUSIC_internal.h"

/* ------------------------------------------------------------------ */
/* Write direct to a MSX-MUSIC register.                              */
/* ------------------------------------------------------------------ */
void msx_music_write_register_internal(const uint8_t reg, const uint8_t value)
{
  /* Longer settle time after a data write (YM2413: ~84 clocks) */
  msx_music_address_port = reg;
  __asm
    ex (sp), hl
    ex (sp), hl
  __endasm;
  msx_music_data_port = value;
  __asm
    ex (sp), hl
    ex (sp), hl
    ex (sp), hl
    ex (sp), hl
  __endasm;
}

/* ------------------------------------------------------------------ */
/* Write a MSX-MUSIC register.                                        */
/* ------------------------------------------------------------------ */
void msx_music_write_register(const uint8_t reg, const uint8_t value)
{
  VIS_OPLL(reg, value);
  msx_music_write_register_internal(reg, value);
}

/* ------------------------------------------------------------------ */
/* Write to a MSX-MUSIC register, redirect percussion to OPL4 WAVE    */
/* ------------------------------------------------------------------ */
void msx_music_write_register_with_wave(const uint8_t reg, const uint8_t value)
{
  VIS_OPLL(reg, value);

  if (reg == OPLL_REG_RHYTHM_MODE)
  {
    moonsound_write_percussion_to_wave(value);
  }
  else
  {
    msx_music_write_register_internal(reg, value);
  }
}