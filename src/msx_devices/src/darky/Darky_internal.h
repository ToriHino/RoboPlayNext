#ifndef __DARKY_INTERNAL_H
#define __DARKY_INTERNAL_H

#include <stdint.h>

void    darky_epsg1_write_register_internal(const uint8_t reg, const uint8_t value);
uint8_t darky_epsg1_read_register_internal(const uint8_t reg);
void    darky_epsg2_write_register_internal(const uint8_t reg, const uint8_t value);
uint8_t darky_epsg2_read_register_internal(const uint8_t reg);

#endif /* __DARKY_INTERNAL_H */
