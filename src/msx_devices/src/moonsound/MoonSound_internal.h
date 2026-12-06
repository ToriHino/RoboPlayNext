#ifndef __MOONSOUND_INTERNAL_H
#define __MOONSOUND_INTERNAL_H

#include <stdint.h>

void moonsound_write_register_array_0_internal(const uint8_t reg, const uint8_t value);
void moonsound_write_register_array_1_internal(const uint8_t reg, const uint8_t value);
void moonsound_write_wave_register_internal(const uint8_t reg, const uint8_t value);

void moonsound_write_percussion_to_wave(const uint8_t drums);
void moonsound_percussion_to_wave_volume(const uint8_t reg, const uint8_t value);

#endif /* __MOONSOUND_INTERNAL_H */
