#ifndef __KONAMI_SCC_INTERNAL_H
#define __KONAMI_SCC_INTERNAL_H

#include <stdint.h>

#define SCC_NR_OF_CHANNELS 5
#define SCC_WAVEFORM_SIZE  32

typedef struct
{
  uint8_t  *waveform[SCC_NR_OF_CHANNELS - 1];
  uint16_t *frequency[SCC_NR_OF_CHANNELS];
  uint8_t  *volume[SCC_NR_OF_CHANNELS];
  uint8_t  *voice_on;
} SCC_REGISTERS;

extern const SCC_REGISTERS g_scc_registers;
extern uint8_t             g_scc_slot;

#endif /* __KONAMI_SCC_INTERNAL_H */
