/*
 * MSX-PSG.h - Driver for the MSX-PSG and optional 2nd PSG.
 *
 * MSX-PSG (Programmable Sound Generator) is part of the MSX standard based on the General
 * Instrument AY-3-8910 sound chip.
 */

#ifndef __MSX_PSG_H
#define __MSX_PSG_H

#include <stdbool.h>
#include <stdint.h>

#define PSG_DESCRIPTION   "PSG"
#define PSG_2_DESCRIPTION "Second PSG"

/* ------------------------------------------------------------------ */
/* I/O port definitions                                               */
/* ------------------------------------------------------------------ */
static __sfr __at 0xA0 psg_register_port;
static __sfr __at 0xA1 psg_value_port;
static __sfr __at 0xA2 psg_read_port;

static __sfr __at 0x10 psg2_register_port;
static __sfr __at 0x11 psg2_value_port;
static __sfr __at 0x12 psg2_read_port;

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
bool psg_present(void);
bool psg_2_present(void);

void psg_reset(void);
void psg_2_reset(void);

void    psg_write_register(const uint8_t reg, const uint8_t value);
uint8_t psg_read_register(const uint8_t reg);
void    psg2_write_register(const uint8_t reg, const uint8_t value);
uint8_t psg2_read_register(const uint8_t reg);

#endif /* __MSX_PSG_H */