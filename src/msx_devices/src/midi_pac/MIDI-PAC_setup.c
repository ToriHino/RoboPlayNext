/*
 * MIDI-PAC_setup.c - OSetup-only routines for the MIDI-PAC device.
 *
 * This code ends up in page 1 and can be swapped out
 */

#pragma codeseg CODE_PAGE_1

#include "midi_pac/MIDI-PAC.h"

#define MIDI_PAC_REG_MODE     0xED
#define MIDI_PAC_REG_DATA_OUT 0xEE

/* ------------------------------------------------------------------ */
/* Send a single byte of MIDI data to the MIDI-PAC device.            */
/* ------------------------------------------------------------------ */
static void midi_pac_send_byte(uint8_t data)
{
  while (midi_pac_readback & 0x01)
  {
  }

  midi_pac_register_address = MIDI_PAC_REG_DATA_OUT;
  uint8_t handshake = midi_pac_readback & 0x02;
  midi_pac_register_data = data;
  while ((midi_pac_readback & 0x02) == handshake)
  {
  }
}

/* ------------------------------------------------------------------ */
/* Probe for a MIDI-PAC device.                                       */
/* ------------------------------------------------------------------ */
bool midi_pac_present(void)
{
  bool found = false;

  uint8_t data = (midi_pac_readback & 0x04) ^ 0x04;
  midi_pac_register_address = 0xf5;
  found = ((midi_pac_readback & 0x04) == data);

  data = (midi_pac_readback & 0x08) ^ 0x08;
  midi_pac_register_data = 0xff;
  found = found && ((midi_pac_readback & 0x08) == data);

  return found;
}

/* ------------------------------------------------------------------ */
/* Returns a string describing the MIDI-PAC device.                   */
/* ------------------------------------------------------------------ */
char *midi_pac_description(void)
{
  return "MIDI-PAC";
}

/* ------------------------------------------------------------------ */
/* Select a MIDI-PAC register.                                        */
/* ------------------------------------------------------------------ */
static void midi_pac_select_register(uint8_t address)
{
  midi_pac_register_address = address;

  for (uint8_t i = 0; i < 16; i++)
  {
  }
}

/* ------------------------------------------------------------------ */
/* Reset MIDI-PAC to the initial state.                               */
/* ------------------------------------------------------------------ */
void midi_pac_reset(void)
{
  midi_pac_select_register(MIDI_PAC_REG_MODE);
  midi_pac_register_data = 1;

  for (uint8_t i = 0; i < 16; i++)
  {
    midi_pac_send_byte(0xB0 + i);
    midi_pac_send_byte(123);
    midi_pac_send_byte(0);
    midi_pac_send_byte(0xB0 + i);
    midi_pac_send_byte(120);
    midi_pac_send_byte(0);
    midi_pac_send_byte(0xB0 + i);
    midi_pac_send_byte(121);
    midi_pac_send_byte(0);
  }
}