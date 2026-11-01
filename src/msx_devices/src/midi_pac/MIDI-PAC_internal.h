#ifndef __MIDI_PAC_INTERNAL_H
#define __MIDI_PAC_INTERNAL_H

#include <stdint.h>

void midi_pac_select_register_internal(const uint8_t address);
void midi_pac_send_byte_internal(const uint8_t data);

#endif /* __MIDI_PAC_INTERNAL_H */
