/*
 * MSX-PSG.c - Driver for the MSX-PSG and optional 2nd PSG.
 *
 * MSX-PSG (Programmable Sound Generator) is part of the MSX standard based on the General Instrument AY-3-8910 sound chip.
 */

#include "msx_devices_availability.h"

#include "vis_hooks.h"
#include "psg/MSX-PSG.h"
#include "MSX-PSG_internal.h"

/* ------------------------------------------------------------------ */
/* Write to a MSX-PSG register.                                       */
/* ------------------------------------------------------------------ */
void psg_write_register(const uint8_t reg, const uint8_t value)
{
  if (g_msx_devices_availability.psg_available)
  {
    VIS_PSG(0, reg, value);
    psg_write_register_internal(reg, value);
  }
}

/* ------------------------------------------------------------------ */
/* Read from a MSX-PSG register.                                      */
/* ------------------------------------------------------------------ */
uint8_t psg_read_register(const uint8_t reg) 
{
  if(!g_msx_devices_availability.psg_available)
  {
    return 0;
  }

  return psg_read_register_internal(reg);
}

/* ------------------------------------------------------------------ */
/* Write to a register of the second PSG.                             */
/* ------------------------------------------------------------------ */
void psg2_write_register(const uint8_t reg, const uint8_t value) 
{
  if (g_msx_devices_availability.psg_2_available)
  {
    VIS_PSG(1, reg, value);
    psg2_write_register_internal(reg, value);
  }
}

/* ------------------------------------------------------------------ */
/* Read from a register of the second PSG.                            */
/* ------------------------------------------------------------------ */
uint8_t psg2_read_register(const uint8_t reg)
{
  if (!g_msx_devices_availability.psg_2_available)
  {
    return 0;
  }

  return psg2_read_register_internal(reg);
}

void psg_write_register_internal(const uint8_t reg, const uint8_t value)
{
  psg_register_port = reg;
  psg_value_port = value;
}

uint8_t psg_read_register_internal(const uint8_t reg)
{
  psg_register_port = reg;
  return psg_read_port;
}

void psg2_write_register_internal(const uint8_t reg, const uint8_t value)
{
  psg2_register_port = reg;
  psg2_value_port = value;
}

uint8_t psg2_read_register_internal(const uint8_t reg)
{
  psg2_register_port = reg;
  return psg2_read_port;
}