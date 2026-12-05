#ifndef __MUSIC_MODULE_INTERNAL_H
#define __MUSIC_MODULE_INTERNAL_H

#include <stdint.h>

/* ------------------------------------------------------------------ */
/* MIDI interface (MC6850 ACIA compatible)                            */
/* ------------------------------------------------------------------ */

/* Value read from the readback port when no device drives the bus. */
#define MUSIC_MODULE_NO_DEVICE        0xFF

/* ACIA control register values (written to music_module_midi_cmd). */
#define ACIA_MASTER_RESET             0x03
#define ACIA_DIV16_8N1                0x15   /* /16 clock = 31250 baud, 8 data bits, no parity, 1 stop bit */

/* ACIA status register bits (read from music_module_midi_readback). */
#define ACIA_STATUS_RX_FULL           0x01
#define ACIA_STATUS_TX_EMPTY          0x02

/* MIDI messages. */
#define MIDI_CONTROL_CHANGE           0xB0
#define MIDI_CC_ALL_SOUND_OFF         120
#define MIDI_CC_RESET_ALL_CONTROLLERS 121
#define MIDI_CC_ALL_NOTES_OFF         123
#define MIDI_NR_OF_CHANNELS           16

void music_module_send_midi_byte_internal(const uint8_t data);

#endif /* __MUSIC_MODULE_INTERNAL_H */
