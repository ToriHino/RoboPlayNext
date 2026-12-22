/*
 * MIDI-PAC_setup.c - OSetup-only routines for the MIDI-PAC device.
 *
 */

#pragma codeseg CODE_PAGE_1

#include "midi_pac/MIDI-PAC.h"
#include "MIDI-PAC_internal.h"

#define MIDI_PAC_REG_MODE 0xED

/* ------------------------------------------------------------------ */
/* Probe for a MIDI-PAC device.                                       */
/* ------------------------------------------------------------------ */
bool midi_pac_present(void)
{
  bool found = false;

  uint8_t data              = (midi_pac_readback & 0x04) ^ 0x04;
  midi_pac_register_address = 0xf5;
  found                     = ((midi_pac_readback & 0x04) == data);

  data                   = (midi_pac_readback & 0x08) ^ 0x08;
  midi_pac_register_data = 0xff;
  found                  = found && ((midi_pac_readback & 0x08) == data);

  return found;
}

/* ------------------------------------------------------------------ */
/* Reset MIDI-PAC to the initial state.                               */
/* ------------------------------------------------------------------ */
void midi_pac_reset(void)
{
  midi_pac_select_register_internal(MIDI_PAC_REG_MODE);
  midi_pac_register_data = 1;

  for (uint8_t i = 0; i < 16; i++)
  {
    midi_pac_send_byte_internal(0xB0 + i);
    midi_pac_send_byte_internal(123);
    midi_pac_send_byte_internal(0);
    midi_pac_send_byte_internal(0xB0 + i);
    midi_pac_send_byte_internal(120);
    midi_pac_send_byte_internal(0);
    midi_pac_send_byte_internal(0xB0 + i);
    midi_pac_send_byte_internal(121);
    midi_pac_send_byte_internal(0);
  }
}