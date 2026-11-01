/*
 * MIDI-PAC.h - Driver for the MIDI-PAC by WORP3 and SuperSoniqs.
 *
 * MIDI-PAC is an expansion for MSX computers, intended to play PSG and MSX-MUSIC over MIDI.
 * Next to that it can also drive MIDI devices in direct mode.
 */

#ifndef __MIDI_PAC_H
#define __MIDI_PAC_H

#include <stdbool.h>
#include <stdint.h>

#define MIDI_PAC_DESCRIPTION "MIDI-PAC"

/* ------------------------------------------------------------------ */
/* I/O port definitions                                               */ 
/* ------------------------------------------------------------------ */
static __sfr __at 0x7C midi_pac_readback;
static __sfr __at 0x7C midi_pac_register_address;
static __sfr __at 0x7D midi_pac_register_data;

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
bool midi_pac_present(void);

void midi_pac_reset(void);

void midi_pac_send_data_1(uint8_t data);
void midi_pac_send_data_2(uint8_t data_1, uint8_t data_2);
void midi_pac_send_data_3(uint8_t data_1, uint8_t data_2, uint8_t data_3);

#endif /* __MIDI_PAC_H */