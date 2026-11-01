#ifndef __MUSIC_MODULE_INTERNAL_H
#define __MUSIC_MODULE_INTERNAL_H

#include <stdint.h>

void music_module_send_midi_byte_internal(const uint8_t data, const uint8_t ready_mask);

#endif /* __MUSIC_MODULE_INTERNAL_H */
