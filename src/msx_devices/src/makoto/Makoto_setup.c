/*
 * Makoto_setup.c - Detection entry point and YM2608 initialization.
 *
 * Kept separate from Makoto.c to match the RoboPlay MoonSound layout.
 */

#pragma codeseg CODE_PAGE_1

#include "makoto/Makoto.h"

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

  if (!makoto_is_available())
  {
    return;
  }

  /* Stop timers and clear timer status flags. */
  makoto_write_register(MAKOTO_BANK_0, 0x27, 0x30);

  /* Enable the OPNA six-channel FM extension (channels 4-6). */
  makoto_write_register(MAKOTO_BANK_0, 0x29, 0x80);

  /* Disable LFO and rhythm playback. */
  makoto_write_register(MAKOTO_BANK_0, 0x22, 0x00);
  makoto_write_register(MAKOTO_BANK_0, 0x10, 0x00);

  /* Key off all six FM channels (YM2608 channel codes 0,1,2,4,5,6). */
  for (channel = 0; channel < 3; channel++)
  {
    makoto_write_register(MAKOTO_BANK_0, 0x28, channel);
    makoto_write_register(MAKOTO_BANK_0, 0x28, (uint8_t)(channel + 4));
  }

  /* Silence and disable the three SSG tone/noise generators. */
  makoto_write_ssg_register(0x07, 0x3F);
  makoto_write_ssg_register(0x08, 0x00);
  makoto_write_ssg_register(0x09, 0x00);
  makoto_write_ssg_register(0x0A, 0x00);

  /* Reset the ADPCM playback/recording engine. */
  makoto_write_adpcm_register(0x00, 0x01);
}
