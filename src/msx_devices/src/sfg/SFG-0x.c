/*
 * SFG-0x.c - Driver for the Yamaha SFG-05 and SFG-01 devices.
 *
 * The Yamaha SFG-05 and SFG-01 are MSX sound expansions featuring a Yamaha YM2151 (OPM) chip.
 * Next to that they also feature a MIDI interface to drive MIDI devices but this is not supported by this driver.
 */

#include "msx_devices_availability.h"

#include "sfg/SFG-0x.h"

/* ------------------------------------------------------------------ */
/* Global state                                                       */
/* ------------------------------------------------------------------ */
static uint8_t g_sfg_slot;
static uint8_t g_sfg_register;
static uint8_t g_sfg_value;

/* ------------------------------------------------------------------ */
/* Set the slot of the SFG-0x device.                                 */
/* ------------------------------------------------------------------ */
void sfg_set_slot(const uint8_t slot)
{
  g_sfg_slot = slot;
}

/* ------------------------------------------------------------------ */
/* Read the status register of the SFG-0x device.                     */
/* ------------------------------------------------------------------ */
uint8_t sfg_read_status_register(void) __naked
{
  __asm
    ld   hl, #SFG_STATUS_REGISTER
    ld   a, (_g_sfg_slot)
    call RDSLT
    ret
  __endasm;
}

/* ------------------------------------------------------------------ */
/* Write to a register of the SFG-0x device.                          */
/* ------------------------------------------------------------------ */
 void sfg_write_register(uint8_t reg, uint8_t value)
{
  g_sfg_register = reg;
  g_sfg_value = value;

  __asm
    ld a, (_g_sfg_register)
    ld e, a
    ld a, (_g_sfg_slot)
    ld hl, #SFG_ADDRESS_REGISTER
    call WRSLT
  __endasm;

  while(sfg_read_status_register() & 0x80);

    __asm
    ld a, (_g_sfg_value)
    ld e, a
    ld a, (_g_sfg_slot)
    ld hl, #SFG_DATA_REGISTER
    call WRSLT
  __endasm;
} 