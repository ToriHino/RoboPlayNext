#ifndef __PLAYSONIQ_INTERNAL_H
#define __PLAYSONIQ_INTERNAL_H

#include <stdint.h>

void    playsoniq_sid_write_register_internal(const uint8_t reg, const uint8_t value);
uint8_t playsoniq_sid_read_register_internal(const uint8_t reg);

#endif /* __PLAYSONIQ_INTERNAL_H */
