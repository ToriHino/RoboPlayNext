/*
 * MusicModule_setup.c - Setup-only routines for the Philips Music Module.
 *
 * This code ends up in page 1 and can be swapped out
 */

#pragma codeseg CODE_PAGE_1

#include "music_module/MusicModule.h"

/* ------------------------------------------------------------------ */
/* I/O port definitions                                               */
/* ------------------------------------------------------------------ */
static __sfr __at 0x00 music_module_midi_cmd;

/* ------------------------------------------------------------------ */
/* Send a byte to the Music Module MIDI interface.                    */
/* ------------------------------------------------------------------ */
static void music_module_send_midi_byte(uint8_t data)
{
  while (!(music_module_midi_readback & 0x01));

  music_module_midi_data = data;
}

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
/* Returns a string describing the Music Module device.               */
/* ------------------------------------------------------------------ */
char *music_module_description(void)
{
  return "Music Module";
}

/* ------------------------------------------------------------------ */
/* Reset Music Module to the initial state.                           */
/* ------------------------------------------------------------------ */
void music_module_reset(void)
{
  for (uint8_t channel = 0; channel < 16; channel++)
  {
    music_module_send_midi_byte(0xB0 + channel);
    music_module_send_midi_byte(123);
    music_module_send_midi_byte(0);
    music_module_send_midi_byte(0xB0 + channel);
    music_module_send_midi_byte(120);
    music_module_send_midi_byte(0);
    music_module_send_midi_byte(0xB0 + channel);
    music_module_send_midi_byte(121);
    music_module_send_midi_byte(0);
  }
}