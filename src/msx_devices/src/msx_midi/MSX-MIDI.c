/*
 * MSX-MIDI.c - Driver for the MSX-MIDI standard.
 *
 * MSX-MIDI is a standard for MSX computers to drive MIDI devices.
 */

#include "msx_devices_availability.h"

#include "vis_hooks.h"

#include "msx_midi/MSX-MIDI.h"
#include "MSX-MIDI_internal.h"

/* ------------------------------------------------------------------ */
/* Global state                                                       */
/* ------------------------------------------------------------------ */
bool g_msx_midi_external = false;

void msx_midi_send_byte_internal(const uint8_t data)
{
  VIS_MIDI(data);

  if (g_msx_midi_external)
  {
    while (!(msx_midi_external_readback & 0x01))
      ;
    msx_midi_external_data = data;
  }
  else
  {
    while (!(msx_midi_readback & 0x01))
      ;
    msx_midi_data = data;
  }
}

/* ------------------------------------------------------------------ */
/* Send a single byte of MIDI data to the MSX-MIDI device.            */
/* ------------------------------------------------------------------ */
void msx_midi_send_data_1(uint8_t data)
{
  if (!g_msx_devices_availability.msx_midi_available)
  {
    return;
  }

  msx_midi_send_byte_internal(data);
}

/* ------------------------------------------------------------------ */
/* Send two bytes of MIDI data to the MSX-MIDI device.               */
/* ------------------------------------------------------------------ */
void msx_midi_send_data_2(uint8_t data_1, uint8_t data_2)
{
  msx_midi_send_data_1(data_1);
  msx_midi_send_data_1(data_2);
}

/* ------------------------------------------------------------------ */
/* Send three bytes of MIDI data to the MSX-MIDI device.              */
/* ------------------------------------------------------------------ */
void msx_midi_send_data_3(uint8_t data_1, uint8_t data_2, uint8_t data_3)
{
  msx_midi_send_data_1(data_1);
  msx_midi_send_data_1(data_2);
  msx_midi_send_data_1(data_3);
}