/* 
 * Darky.c - Driver for SuperSoniqs Darky
 *
 * Darky is a MSX sound expansion featuring two MicroChip Technology AY8930 (ePSG) chips.
 */

 #include "msx_devices_availability.h"

#include "vis_hooks.h"
#include "darky/Darky.h"
 #include "Darky_internal.h"

/* ------------------------------------------------------------------ */
/* Write to an ePSG1 register.                                        */
/* ------------------------------------------------------------------ */
void darky_epsg1_write_register(const uint8_t reg, const uint8_t value)
{
  if (g_msx_devices_availability.darky_available)
  {
    VIS_PSG(0, reg, value);
    darky_epsg1_write_register_internal(reg, value);
  }
}

/* ------------------------------------------------------------------ */
/* Read from an ePSG1 register.                                       */
/* ------------------------------------------------------------------ */
uint8_t darky_epsg1_read_register(const uint8_t reg)
{
  if (!g_msx_devices_availability.darky_available)
  {
    return 0;
  }

  return darky_epsg1_read_register_internal(reg);
}

/* ------------------------------------------------------------------ */
/* Write to an ePSG2 register.                                        */
/* ------------------------------------------------------------------ */
void darky_epsg2_write_register(const uint8_t reg, const uint8_t value)
{
  if (g_msx_devices_availability.darky_available)
  {
    VIS_PSG(1, reg, value);
    darky_epsg2_write_register_internal(reg, value);
  }
}

/* ------------------------------------------------------------------ */
/* Read from an ePSG2 register.                                       */
/* ------------------------------------------------------------------ */
uint8_t darky_epsg2_read_register(const uint8_t reg)
{
  if (!g_msx_devices_availability.darky_available)
  {
    return 0;
  }

  return darky_epsg2_read_register_internal(reg);
}

void darky_epsg1_write_register_internal(const uint8_t reg, const uint8_t value)
{
  darky_epsg1_index_port = reg;
  darky_epsg1_write_port = value;
}

uint8_t darky_epsg1_read_register_internal(const uint8_t reg)
{
  darky_epsg1_index_port = reg;
  return darky_epsg1_read_port;
}

void darky_epsg2_write_register_internal(const uint8_t reg, const uint8_t value)
{
  darky_epsg2_index_port = reg;
  darky_epsg2_write_port = value;
}

uint8_t darky_epsg2_read_register_internal(const uint8_t reg)
{
  darky_epsg2_index_port = reg;
  return darky_epsg2_read_port;
}
