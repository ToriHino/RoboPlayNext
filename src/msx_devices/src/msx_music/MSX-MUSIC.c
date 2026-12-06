/*
 * MSX-MUSIC.c - Driver for the MSX-MUSIC standard.
 *
 * MSX-MUSIC is a standard for MSX featuring a Yamaha YM2413 (OPLL) FM chip.
 */
 
#include "opll.h"
#include "vis_hooks.h"
 
#include "moonsound/MoonSound.h"
#include "moonsound/MoonSound_percussion_to_wave.h"
#include "msx_music/MSX-MUSIC.h"
#include "MSX-MUSIC_io.h"
 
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
    moonsound_write_percussion_to_wave_stub(value);
  }
  else
  {
    msx_music_write_register_internal(reg, value);
    if (reg >= OPLL_REG_VOLUME_BASE + 6 && reg <= OPLL_REG_VOLUME_BASE + 8)
    {
      moonsound_percussion_to_wave_volume_stub(reg, value);
    }
  }
}