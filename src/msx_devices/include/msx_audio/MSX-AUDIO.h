/*
 * MSX-AUDIO.h - Driver for the MSX-AUDIO standard.
 *
 * MSX-AUDIO is a standard for MSX featuring a Yamaha Y8950 (OPL1) FM chip and ADPCM sample support.
 */

#ifndef __MSX_AUDIO_H
#define __MSX_AUDIO_H

#include <stdbool.h>
#include <stdint.h>

#define MSX_AUDIO_DESCRIPTION "MSX-AUDIO"

/* ------------------------------------------------------------------ */
/* I/O port definitions.                                              */
/* ------------------------------------------------------------------ */
static __sfr __at 0xC0 msx_audio_status_port;

static __sfr __at 0xC0 msx_audio_address_port;
static __sfr __at 0xC1 msx_audio_data_port;

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
bool msx_audio_present(void);

void msx_audio_reset(void);
void msx_audio_reset_timer_flag(void);
void msx_audio_set_timer(const uint16_t deci_hz);
void msx_audio_stop_timer(void);

uint8_t msx_audio_read_status_register(void);
void    msx_audio_write_fm_register(const uint8_t reg, const uint8_t value);
uint8_t msx_audio_read_fm_register(const uint8_t reg);

void msx_audio_write_adpcm(const uint8_t reg, const uint8_t value);

void msx_audio_write_adpcm_data(const uint8_t *const data, const uint16_t size);

#endif /* __MSX_AUDIO_H */