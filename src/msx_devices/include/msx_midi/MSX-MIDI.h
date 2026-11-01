/*
 * MSX-MIDI.h - Driver for the MSX-MIDI standard.
 *
 * MSX-MIDI is a standard for MSX computers to drive MIDI devices.
 */

#ifndef __MSX_MIDI_H
#define __MSX_MIDI_H

#include <stdbool.h>
#include <stdint.h>

#define MSX_MIDI_DESCRIPTION "MSX-MIDI"

/* ------------------------------------------------------------------ */
/* I/O port definitions                                               */ 
/* ------------------------------------------------------------------ */
static __sfr __at 0xe8 msx_midi_data;
static __sfr __at 0xe9 msx_midi_readback;
static __sfr __at 0xe9 msx_midi_cmd;

static __sfr __at 0xe0 msx_midi_external_data;
static __sfr __at 0xe1 msx_midi_external_readback;
static __sfr __at 0xe1 msx_midi_external_cmd;

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
bool msx_midi_present(void);

void msx_midi_reset(void);

void msx_midi_send_data_1(uint8_t data);
void msx_midi_send_data_2(uint8_t data_1, uint8_t data_2);
void msx_midi_send_data_3(uint8_t data_1, uint8_t data_2, uint8_t data_3);

#endif /* __MSX_MIDI_H */