/*
 * PlaySoniq.h - Driver for the PlaySoniq device by SuperSoniqs.
 *
 * The PlaySoniq is an expansion for MSX computers, based on the SID chip from the Commodore 64.
 * Next to that it also provides SCC and SN76489 sound chips, but those are not supported by this
 * driver.
 */

#ifndef __PLAYSONIQ_H
#define __PLAYSONIQ_H

#include <stdbool.h>
#include <stdint.h>

#define PLAYSONIQ_DESCRIPTION "PlaySoniq"

/* ------------------------------------------------------------------ */
/* I/O port definitions                                               */
/* ------------------------------------------------------------------ */
static __sfr __at 0x2A playsoniq_sid_register_port;
static __sfr __at 0x2B playsoniq_sid_data_port;

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
bool playsoniq_present(void);

void playsoniq_reset(void);

void    playsoniq_sid_write_register(const uint8_t reg, const uint8_t value);
uint8_t playsoniq_sid_read_register(const uint8_t reg);

#endif /* __PLAYSONIQ_H */