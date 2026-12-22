/*
 * Darky_setup.c - Setup-only routines for the Darky device.
 *
 */

#pragma codeseg CODE_PAGE_1

#include "darky/Darky.h"
#include "Darky_internal.h"

#define DARKY_DEVICE_ID 0xAA

/* ------------------------------------------------------------------ */
/* I/O port definitions                                               */
/* ------------------------------------------------------------------ */
static __sfr __at 0x40 darky_switched_io_port;
static __sfr __at 0x42 darky_register_port;

/* ------------------------------------------------------------------ */
/* Delay routine used to wait for the Darky device to be ready.       */
/* ------------------------------------------------------------------ */
static inline void darky_delay(void)
{
  __asm__("ex (sp), ix");
  __asm__("ex (sp), ix");
}

/* ------------------------------------------------------------------ */
/* Write the Darky register index.                                    */
/* ------------------------------------------------------------------ */
static void darky_write_register_index(uint8_t reg)
{
  darky_register_port = (reg | 0x80);
  darky_delay();
}

/* ------------------------------------------------------------------ */
/* Write the Darky register data.                                     */
/* ------------------------------------------------------------------ */
static void darky_write_register(uint8_t reg, uint8_t data)
{
  darky_write_register_index(reg);
  darky_register_port = (data & 0x7f);
  darky_delay();
  darky_delay();
}

/* ------------------------------------------------------------------ */
/* Probe for a Darky device.                                          */
/* ------------------------------------------------------------------ */
bool darky_present(void)
{
  darky_switched_io_port = DARKY_DEVICE_ID;
  return darky_switched_io_port == (uint8_t) ~DARKY_DEVICE_ID;
}

/* ------------------------------------------------------------------ */
/* Reset Darky device to the initial state.                           */
/* ------------------------------------------------------------------ */
void darky_reset(void)
{
  darky_write_register(0x40, 0x00);

  darky_write_register(0x0B, 63);
  darky_write_register(0x1B, 63);

  darky_write_register(0x00, 15);
  darky_write_register(0x01, 7);
  darky_write_register(0x02, 0);

  darky_write_register(0x10, 0);
  darky_write_register(0x11, 7);
  darky_write_register(0x12, 15);

  darky_write_register(0x03, 15);
  darky_write_register(0x04, 7);
  darky_write_register(0x05, 0);

  darky_write_register(0x13, 0);
  darky_write_register(0x14, 7);
  darky_write_register(0x15, 15);

  for (uint8_t i = 8; i < 11; i++)
  {
    darky_epsg1_write_register_internal(i, 0x00);
    darky_epsg2_write_register_internal(i, 0x00);
  }

  for (uint8_t i = 0; i < 14; i++)
  {
    darky_epsg1_write_register_internal(i, 0x00);
    darky_epsg2_write_register_internal(i, 0x00);
  }
}