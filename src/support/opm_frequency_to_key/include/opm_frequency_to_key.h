/*
 * Frequency to key conversion routine used from VGMPlay by Grauw
 *
 */

#ifndef __OPM_FREQUENCY_TO_KEY_H
#define __OPM_FREQUENCY_TO_KEY_H

#include <stdint.h>

extern uint8_t g_key_code;
extern uint8_t g_key_fraction;

void opm_frequency2key(uint8_t msb, uint8_t lsb);

#endif /* __OPM_FREQUENCY_TO_KEY_H */