/*
 * MSX-MIDI_setup.c - Setup-only routines for the MSX-MIDI device.
 *
 */

#pragma codeseg CODE_PAGE_1

#include "msx_midi/MSX-MIDI.h"
#include "MSX-MIDI_internal.h"

/* ------------------------------------------------------------------ */
/* I/O port definitions                                               */
/* ------------------------------------------------------------------ */
static __sfr __at 0xe2 msx_midi_external_ctrl;

/* ------------------------------------------------------------------ */
/* Probe for a MSX-MIDI device.                                       */
/* ------------------------------------------------------------------ */
bool msx_midi_present(void)
{
  msx_midi_external_ctrl = 0x01;
  msx_midi_external_cmd  = 0x01;
  if (msx_midi_external_readback == 0x05)
  {
    g_msx_midi_external = true;
    return true;
  }

  msx_midi_cmd = 0x01;
  if (msx_midi_readback == 0x05)
  {
    g_msx_midi_external = false;
    return true;
  }

  return false;
}

/* ------------------------------------------------------------------ */
/* Reset the MSX-MIDI device.                                         */
/* ------------------------------------------------------------------ */
void msx_midi_reset(void)
{
  for (uint8_t channel = 0; channel < 16; channel++)
  {
    msx_midi_send_byte_internal(0xB0 + channel);
    msx_midi_send_byte_internal(123);
    msx_midi_send_byte_internal(0);
    msx_midi_send_byte_internal(0xB0 + channel);
    msx_midi_send_byte_internal(120);
    msx_midi_send_byte_internal(0);
    msx_midi_send_byte_internal(0xB0 + channel);
    msx_midi_send_byte_internal(121);
    msx_midi_send_byte_internal(0);
  }
}
