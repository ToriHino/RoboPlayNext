#ifndef __MSX_MIDI_INTERNAL_H
#define __MSX_MIDI_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

extern bool g_msx_midi_external;

void msx_midi_send_byte_internal(const uint8_t data);

#endif /* __MSX_MIDI_INTERNAL_H */
