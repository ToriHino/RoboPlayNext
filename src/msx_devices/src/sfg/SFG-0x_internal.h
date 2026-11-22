#ifndef __SFG_0X_INTERNAL_H
#define __SFG_0X_INTERNAL_H

#include <stdint.h>

extern uint8_t g_sfg_slot;

void sfg_write_register_internal(uint8_t reg, uint8_t value);

#endif /* __SFG_0X_INTERNAL_H */
