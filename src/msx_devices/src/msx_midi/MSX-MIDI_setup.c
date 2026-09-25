/*
 * MSX-MIDI_setup.c - Setup-only routines for the MSX-MIDI device.
 *
 * This code ends up in page 1 and can be swapped out
 */

#pragma codeseg CODE_PAGE_1

#include "msx_midi/MSX-MIDI.h"

static bool g_msx_midi_external;    // TODO: tobe shared with non-overlay MSX-MIDI.c

/* ------------------------------------------------------------------ */
/* I/O port definitions                                               */ 
/* ------------------------------------------------------------------ */
static __sfr __at 0xe2 msx_midi_external_ctrl;

/* ------------------------------------------------------------------ */
/* Send a byte to the MSX-MIDI device.                                */
/* ------------------------------------------------------------------ */
static void msx_midi_send_byte(uint8_t data)
{
  if (g_msx_midi_external)
  {
    while (!(msx_midi_external_readback & 0x01));
    msx_midi_external_data = data;
  }
  else
  {
    while (!(msx_midi_readback & 0x01));
    msx_midi_data = data;
  }
}

/* ------------------------------------------------------------------ */
/* Probe for a MSX-MIDI device.                                       */
/* ------------------------------------------------------------------ */
bool msx_midi_present(void)
{
  msx_midi_external_ctrl = 0x01;
  msx_midi_external_cmd = 0x01;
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
/* Returns a string describing the MSX-MIDI device.                  */
/* ------------------------------------------------------------------ */
char *msx_midi_description(void)
{
  return "MSX-MIDI";
}
/* ------------------------------------------------------------------ */
/* Reset the MSX-MIDI device.                                         */
/* ------------------------------------------------------------------ */
void msx_midi_reset(void)
{
  for (uint8_t channel = 0; channel < 16; channel++)
  {
    msx_midi_send_byte(0xB0 + channel);
    msx_midi_send_byte(123);
    msx_midi_send_byte(0);
    msx_midi_send_byte(0xB0 + channel);
    msx_midi_send_byte(120);
    msx_midi_send_byte(0);
    msx_midi_send_byte(0xB0 + channel);
    msx_midi_send_byte(121);
    msx_midi_send_byte(0);
  }
}

