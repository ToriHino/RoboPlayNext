/*
 * MSX-PSG_setup.c - Setup-only routines for MSX-PSG detection/reset.
 *
 * This code ends up in page 1 and can be swapped out
 */

#pragma codeseg CODE_PAGE_1

#include "psg/MSX-PSG.h"

/* ------------------------------------------------------------------ */
/* Write to a register of the MSX-PSG device.                         */
/* ------------------------------------------------------------------ */
static void psg_write_register_local(const uint8_t reg, const uint8_t value)
{
  psg_register_port = reg;
  psg_value_port = value;
}

/* ------------------------------------------------------------------ */
/* Write to a register of the second PSG device.                      */
/* ------------------------------------------------------------------ */
static void psg2_write_register_local(const uint8_t reg, const uint8_t value)
{
  psg2_register_port = reg;
  psg2_value_port = value;
}

/* ------------------------------------------------------------------ */
/* Read a register of the second PSG device.                          */
/* ------------------------------------------------------------------ */
static uint8_t psg2_read_register_local(const uint8_t reg)
{
  psg2_register_port = reg;
  return psg2_read_port;
}

/* ------------------------------------------------------------------ */
/* Probe for a  PSG device.                                           */
/* ------------------------------------------------------------------ */
bool psg_present(void)
{
  // PSG is always present
  return true;
}

/* ------------------------------------------------------------------ */
/* Probe for a second PSG device.                                     */
/* ------------------------------------------------------------------ */
bool psg_2_present(void)
{
  uint8_t original = psg2_read_register_local(0x00);
  uint8_t probe = original ^ 0xFF;

  psg2_write_register_local(0x00, probe);
  bool present = (psg2_read_register_local(0x00) == probe);
  psg2_write_register_local(0x00, original);

  return present;
}

/* ------------------------------------------------------------------ */
/* Returns a string describing the MSX-PSG device.                    */
/* ------------------------------------------------------------------ */
char *psg_description(void)
{
  if (psg_2_present())
  {
    return "MSX-PSG with 2nd PSG";
  }

  return "MSX-PSG";
}

/* ------------------------------------------------------------------ */
/* Reset MSX-PSG to the initial state.                                */
/* ------------------------------------------------------------------ */
void psg_reset(void)
{
  for (uint8_t reg = 0; reg < 16; reg++)
  {
    psg_write_register_local(reg, 0x00);
  }
}

/* ------------------------------------------------------------------ */
/* Reset second PSG to the initial state.                             */
/* ------------------------------------------------------------------ */
void psg_2_reset(void)
{
  for (uint8_t reg = 0; reg < 16; reg++)
  {
    psg2_write_register_local(reg, 0x00);
  }
}