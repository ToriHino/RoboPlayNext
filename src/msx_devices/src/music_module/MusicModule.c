/*
 * MusicModule.c - Driver for the Philips Music Module.
 *
 * The Music Module (NMS1205) is a sound expansion for MSX computers. It provides the MSX-AUDIO standard
 * and an additional MIDI interface to drive MIDI devices. This driver only implements the MIDI interface,
 * as the MSX-AUDIO standard is already implemented in the MSX-AUDIO driver.
 */

#include "msx_devices_availability.h"

#include "vis_hooks.h"

#include "music_module/MusicModule.h"
#include "MusicModule_internal.h"

#define MIDI_MUSIC_MODULE_TX_READY  0x02

void music_module_send_midi_byte_internal(const uint8_t data)
{
  VIS_MIDI(data);
  
  // Wait until the Music Module is ready to transmit the next byte
  while (!(music_module_midi_readback & MIDI_MUSIC_MODULE_TX_READY));
  
  music_module_midi_data = data;
}

/* ------------------------------------------------------------------ */
/* Send a single byte of MIDI data to the Music Module device.        */
/* ------------------------------------------------------------------ */
void music_module_send_midi_data_1(uint8_t data)
{
  if (g_msx_devices_availability.music_module_available)
  {
    music_module_send_midi_byte_internal(data);
  }
}

/* ------------------------------------------------------------------ */
/* Send two bytes of MIDI data to the Music Module device.            */
/* ------------------------------------------------------------------ */
void music_module_send_midi_data_2(uint8_t data_1, uint8_t data_2)
{ 
  music_module_send_midi_data_1(data_1);
  music_module_send_midi_data_1(data_2);
}

/* ------------------------------------------------------------------ */
/* Send three bytes of MIDI data to the Music Module device.          */
/* ------------------------------------------------------------------ */
void music_module_send_midi_data_3(uint8_t data_1, uint8_t data_2, uint8_t data_3)
{
  music_module_send_midi_data_1(data_1);
  music_module_send_midi_data_1(data_2);
  music_module_send_midi_data_1(data_3);
}