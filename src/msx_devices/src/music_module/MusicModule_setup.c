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
/* Send a three byte MIDI control change message.                     */
/* ------------------------------------------------------------------ */
static void music_module_send_control_change(const uint8_t channel, const uint8_t controller,
                                             const uint8_t value)
{
  music_module_send_midi_byte_internal(MIDI_CONTROL_CHANGE + channel);
  music_module_send_midi_byte_internal(controller);
  music_module_send_midi_byte_internal(value);
}

/* ------------------------------------------------------------------ */
/* Reset Music Module to the initial state.                           */
/* ------------------------------------------------------------------ */
void music_module_reset(void)
{
  music_module_midi_cmd = ACIA_MASTER_RESET;
  music_module_midi_cmd = ACIA_DIV16_8N1;

  for (uint8_t channel = 0; channel < MIDI_NR_OF_CHANNELS; channel++)
  {
    music_module_send_control_change(channel, MIDI_CC_ALL_NOTES_OFF, 0);
    music_module_send_control_change(channel, MIDI_CC_ALL_SOUND_OFF, 0);
    music_module_send_control_change(channel, MIDI_CC_RESET_ALL_CONTROLLERS, 0);
  }
}