/*
 * PlaySoniq_setup.c - Setup-only routines for PlaySoniq.
 *
 * This code ends up in page 1 and can be swapped out
 */

#pragma codeseg CODE_PAGE_1

#include "sid.h"

#include "playsoniq/PlaySoniq.h"

typedef enum
{
  SID_TYPE_6581,
  SID_TYPE_8580
} SID_TYPE;

/* ------------------------------------------------------------------ */
/* I/O ports                                                          */
/* ------------------------------------------------------------------ */
static __sfr __at 0x2C playsoniq_status_port;

/* ------------------------------------------------------------------ */
/* Global state                                                       */
/* ------------------------------------------------------------------ */
static SID_TYPE g_sid_type;

/* ------------------------------------------------------------------ */
/* Write to a SID register on the PlaySoniq device.                   */
/* ------------------------------------------------------------------ */
static void playsoniq_sid_write_register_local(const uint8_t reg, const uint8_t value)
{
  playsoniq_sid_register_port = reg;
  playsoniq_sid_data_port = value;
}

/* ------------------------------------------------------------------ */
/* Read a SID register on the PlaySoniq device.                       */
/* ------------------------------------------------------------------ */
static uint8_t playsoniq_sid_read_register_local(const uint8_t reg)
{
  playsoniq_sid_register_port = reg;
  return playsoniq_sid_data_port;
}

/* ------------------------------------------------------------------ */
/* Probe for a PlaySoniq device.                                      */
/* ------------------------------------------------------------------ */
bool playsoniq_present(void)
{
  playsoniq_sid_write_register_local(SID_REG_VOICE1_FREQ_LO, 0xff);

  if (playsoniq_sid_read_register_local(SID_REG_VOICE1_FREQ_LO) != 0xff)
  {
    return false;
  }

  playsoniq_sid_write_register_local(SID_REG_VOICE1_FREQ_LO, 0x00);
  g_sid_type = ((playsoniq_status_port & 1) == 1) ? SID_TYPE_8580 : SID_TYPE_6581;
  return true;
}

/* ------------------------------------------------------------------ */
/* Returns a description of the PlaySoniq device.                     */
/* ------------------------------------------------------------------ */
char *playsoniq_description(void)
{
  if (g_sid_type == SID_TYPE_6581)
  {
    return "PlaySoniq with SID 6581";
  }

  return "PlaySoniq with SID 8580";
}

/* ------------------------------------------------------------------ */
/* Reset the PlaySoniq device.                                        */
/* ------------------------------------------------------------------ */
void playsoniq_reset(void)
{
  for (uint8_t i = SID_REG_VOICE1_FREQ_LO; i < SID_REG_POT_X; i++)
  {
    playsoniq_sid_write_register_local(i, 0x00);
  }
}