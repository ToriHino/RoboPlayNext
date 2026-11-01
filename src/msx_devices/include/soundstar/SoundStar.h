/*
 * SoundStar.h - Driver for the PlaySoniqs SoundStar device.
 *
 * The SoundStar is an MSX sound expansion featuring a Philips SAA1099 chip.
 */

#ifndef __SOUNDSTAR_H
#define __SOUNDSTAR_H

#include <stdbool.h>
#include <stdint.h>

#define SOUNDSTAR_DESCRIPTION "SoundStar"

/* ------------------------------------------------------------------ */
/* I/O port definitions                                               */
/* ------------------------------------------------------------------ */
static __sfr __at 0x05 soundstar_register_port;
static __sfr __at 0x04 soundstar_value_port;

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
bool soundstar_present(void);

void soundstar_reset(void);

void soundstar_write_register(const uint8_t reg, const uint8_t value);
uint8_t soundstar_read_register(const uint8_t reg);

#endif /* __SOUNDSTAR_H */