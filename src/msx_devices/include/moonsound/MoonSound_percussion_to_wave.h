#ifndef __MOONSOUND_PERCUSSION_TO_WAVE_H
#define __MOONSOUND_PERCUSSION_TO_WAVE_H

#include <stdint.h>

void moonsound_percussion_to_wave_init(void);
void moonsound_write_percussion_to_wave_stub(const uint8_t drums);
void moonsound_percussion_to_wave_volume_stub(const uint8_t reg, const uint8_t value);

#endif /* __MOONSOUND_PERCUSSION_TO_WAVE_H */