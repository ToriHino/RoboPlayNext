#ifndef __MSX_PSG_INTERNAL_H
#define __MSX_PSG_INTERNAL_H

#include <stdint.h>

void    psg_write_register_internal(const uint8_t reg, const uint8_t value);
uint8_t psg_read_register_internal(const uint8_t reg);
void    psg2_write_register_internal(const uint8_t reg, const uint8_t value);
uint8_t psg2_read_register_internal(const uint8_t reg);

#endif /* __MSX_PSG_INTERNAL_H */
