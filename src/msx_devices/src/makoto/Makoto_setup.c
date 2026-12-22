/*
 * Makoto_setup.c - Detection entry point and YM2608 initialization.
 *
 * Uses makoto_write_register_internal() so the reset can program the timer
 * and IRQ registers that the public write path blocks.
 */

#pragma codeseg CODE_PAGE_1

#include "makoto/Makoto.h"
#include "Makoto_internal.h"

bool makoto_init(void)
{
  if (!makoto_present())
  {
    return false;
  }

  makoto_reset();
  return true;
}

void makoto_reset(void)
{
  uint8_t channel;
  uint8_t reg;

  if (!makoto_is_available())
  {
    return;
  }

  /* Stop timers and clear timer status flags. */
  makoto_write_register_internal(MAKOTO_BANK_0, 0x27, 0x30);

  /* Enable the OPNA six-channel FM extension (channels 4-6), all IRQs disabled. */
  makoto_write_register_internal(MAKOTO_BANK_0, 0x29, 0x80);

  /* Disable LFO and rhythm playback. */
  makoto_write_register_internal(MAKOTO_BANK_0, 0x22, 0x00);
  makoto_write_register_internal(MAKOTO_BANK_0, 0x10, 0x00);

  /* Key off all six FM channels (YM2608 channel codes 0,1,2,4,5,6). */
  for (channel = 0; channel < 3; channel++)
  {
    makoto_write_register_internal(MAKOTO_BANK_0, 0x28, channel);
    makoto_write_register_internal(MAKOTO_BANK_0, 0x28, (uint8_t) (channel + 4));
  }

  /* Silence and disable the three SSG tone/noise generators. */
  makoto_write_register_internal(MAKOTO_BANK_0, 0x07, 0x3F);
  for (reg = 0x08; reg <= 0x0A; reg++)
  {
    makoto_write_register_internal(MAKOTO_BANK_0, reg, 0x00);
  }

  /* Reset the ADPCM playback/recording engine. */
  makoto_write_register_internal(MAKOTO_BANK_1, 0x00, 0x01);
}

/*
 * Called by the host each time a player declares AUDIO_TYPE_OPNA.
 *
 * FM output of the YM2608 is only audible when the L/R bits of the pan registers
 * (0xB4-0xB6, both banks) are set. OPN logs never write these registers, and OPNA
 * logs that care about panning overwrite them, so set both outputs on first.
 */
void makoto_init_pan(void)
{
  uint8_t reg;

  if (!makoto_is_available())
  {
    return;
  }

  for (reg = 0xB4; reg <= 0xB6; reg++)
  {
    makoto_write_register_internal(MAKOTO_BANK_0, reg, 0xC0);
    makoto_write_register_internal(MAKOTO_BANK_1, reg, 0xC0);
  }
}