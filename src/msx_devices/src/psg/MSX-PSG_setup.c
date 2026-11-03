/*
 * MSX-PSG_setup.c - Setup-only routines for MSX-PSG detection/reset.
 *
 */

#pragma codeseg CODE_PAGE_1

#include "psg/MSX-PSG.h"
#include "MSX-PSG_internal.h"

/* ------------------------------------------------------------------ */
/* Probe for a  PSG device.                                           */
/* ------------------------------------------------------------------ */
bool psg_present(void)
{
  // PSG is always present
  return true;
}

/* ------------------------------------------------------------------ */
/* Probe for a second PSG device. A failed read-back is inconclusive: */
/* some implementations do not respond to reads on the output port.  */
/* ------------------------------------------------------------------ */
bool psg_2_present(void)
{
  uint8_t original = psg2_read_register_internal(0x00);
  uint8_t probe = original ^ 0xFF;

  psg2_write_register_internal(0x00, probe);
  bool present = (psg2_read_register_internal(0x00) == probe);
  psg2_write_register_internal(0x00, original);

  return present;
}

/* ------------------------------------------------------------------ */
/* Reset MSX-PSG to the initial state.                                */
/* ------------------------------------------------------------------ */
void psg_reset(void)
{
  for (uint8_t reg = 0; reg < 16; reg++)
  {
    psg_write_register_internal(reg, 0x00);
  }
}

/* ------------------------------------------------------------------ */
/* Reset second PSG to the initial state.                             */
/* ------------------------------------------------------------------ */
void psg_2_reset(void)
{
  for (uint8_t reg = 0; reg < 16; reg++)
  {
    psg2_write_register_internal(reg, 0x00);
  }
}