#ifndef __MAKOTO_INTERNAL_H
#define __MAKOTO_INTERNAL_H

#include <stdint.h>
void makoto_write_register_internal(const uint8_t bank, const uint8_t reg, const uint8_t value);

#endif /* __MAKOTO_INTERNAL_H */