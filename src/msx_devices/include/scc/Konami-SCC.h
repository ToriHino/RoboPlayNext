/**
 * Konami-SCC.h - Driver for Konami SCC support.
 *
 * Konami's Sound Custom Chip is a sound extension used in some Konami MSX cartridges featuring a K051649 (SCC) sound chip.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#define SCC_BANK_SELECT     ((uint8_t *)0x9000)
#define SCC_REGISTER_BASE   ((uint8_t *)0x9800)

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
bool scc_present(void);
char *scc_description(void);

void scc_set_slot(const uint8_t slot);
uint8_t scc_get_slot(void);

void scc_reset(void);

void scc_write_register(const uint8_t reg, const uint8_t value);
void scc_set_waveform(const uint8_t channel, const uint8_t* waveform);
void scc_set_frequency(const uint8_t channel, const uint16_t frequency); 
void scc_set_volume(const uint8_t channel, const uint8_t volume);