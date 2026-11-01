/*
 * MusicModule.h - Driver for the Philips Music Module.
 *
 * The Music Module (NMS1205) is a sound expansion for MSX computers. It provides the MSX-AUDIO standard
 * and an additional MIDI interface to drive MIDI devices. This driver only implements the MIDI interface,
 * as the MSX-AUDIO standard is already implemented in the MSX-AUDIO driver.
 */

#ifndef __MUSIC_MODULE_H
#define __MUSIC_MODULE_H

#include <stdbool.h>
#include <stdint.h>

#define MUSIC_MODULE_DESCRIPTION "Music-Module"

/* ------------------------------------------------------------------ */
/* I/O port definitions                                               */
/* ------------------------------------------------------------------ */
static __sfr __at 0x00 music_module_midi_cmd;
static __sfr __at 0x01 music_module_midi_data;
static __sfr __at 0x04 music_module_midi_readback;

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
bool music_module_present(void);

void music_module_reset(void);

void music_module_send_midi_data_1(uint8_t data);
void music_module_send_midi_data_2(uint8_t data_1, uint8_t data_2);
void music_module_send_midi_data_3(uint8_t data_1, uint8_t data_2, uint8_t data_3);

#endif /* __MUSIC_MODULE_H */