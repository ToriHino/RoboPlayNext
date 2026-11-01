/*
 * MusicModule_setup.c - Setup-only routines for the Philips Music Module.
 *
 */

#pragma codeseg CODE_PAGE_1

#include "music_module/MusicModule.h"
#include "MusicModule_internal.h"

/* ------------------------------------------------------------------ */
/* Probe for a Music Module device.                                   */
/* ------------------------------------------------------------------ */
bool music_module_present(void)
{
  bool found = false;

  if (music_module_midi_readback != 0xFF)
  {
    found = true;  
  }

  return found;
}

/* ------------------------------------------------------------------ */
/* Reset Music Module to the initial state.                           */
/* ------------------------------------------------------------------ */
void music_module_reset(void)
{
  // Reset Music Module MIDI interface
  music_module_midi_cmd = 3;                          ; 
  
  // Configure 31250 baud
  music_module_midi_cmd = 21;
  
  for (uint8_t channel = 0; channel < 16; channel++)
  {
    music_module_send_midi_byte_internal(0xB0 + channel, 0x02);
    music_module_send_midi_byte_internal(123, 0x02);
    music_module_send_midi_byte_internal(0, 0x02);
    music_module_send_midi_byte_internal(0xB0 + channel, 0x02);
    music_module_send_midi_byte_internal(120, 0x02);
    music_module_send_midi_byte_internal(0, 0x02);
    music_module_send_midi_byte_internal(0xB0 + channel, 0x02);
    music_module_send_midi_byte_internal(121, 0x02);
    music_module_send_midi_byte_internal(0, 0x02);
  }
}