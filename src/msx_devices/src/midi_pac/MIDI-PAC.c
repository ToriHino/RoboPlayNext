/*
 * MIDI-PAC.c - Driver for the MIDI-PAC by WORP3 and SuperSoniqs.
 * 
 * MIDI-PAC is an expansion for MSX computers, intended to play PSG and MSX-MUSIC over MIDI.
 * Next to that it can also drive MIDI devices in direct mode.
 */

#include "msx_devices_availability.h"

#include "vis_hooks.h"

#include "midi_pac/MIDI-PAC.h"
#include "MIDI-PAC_internal.h"

#define MIDI_PAC_REG_DATA_OUT 0xEE
 
void midi_pac_select_register_internal(const uint8_t address)
{
  midi_pac_register_address = address;

  // A delay is needed for Turbo-R
  for(uint8_t i = 0; i < 16; i++);
}

void midi_pac_send_byte_internal(const uint8_t data)
{
  VIS_MIDI(data);

  while (midi_pac_readback & 0x01);

  midi_pac_select_register_internal(MIDI_PAC_REG_DATA_OUT);
  uint8_t handshake = midi_pac_readback & 0x02;
  midi_pac_register_data = data;
  while ((midi_pac_readback & 0x02) == handshake)
  {
  }
}

/* ------------------------------------------------------------------ */
/* Send a single byte of MIDI data to the MIDI-PAC device.            */
/* ------------------------------------------------------------------ */
void midi_pac_send_data_1(uint8_t data)
{
  if (!g_msx_devices_availability.midi_pac_available)
  {
    return;
  }

  midi_pac_send_byte_internal(data);
}

/* ------------------------------------------------------------------ */
/* Send two bytes of MIDI data to the MIDI-PAC device.               */
/* ------------------------------------------------------------------ */
void midi_pac_send_data_2(uint8_t data_1, uint8_t data_2)
{
  midi_pac_send_data_1(data_1);
  midi_pac_send_data_1(data_2);
}

/* ------------------------------------------------------------------ */
/* Send three bytes of MIDI data to the MIDI-PAC device.             */
/* ------------------------------------------------------------------ */
void midi_pac_send_data_3(uint8_t data_1, uint8_t data_2, uint8_t data_3)
{
  midi_pac_send_data_1(data_1);
  midi_pac_send_data_1(data_2);
  midi_pac_send_data_1(data_3);
}
