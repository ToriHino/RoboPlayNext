/*
 * MSX-MUSIC.h - Driver for the MSX-MUSIC standard.
 *
 * MSX-MUSIC is a standard for MSX featuring a Yamaha YM2413 (OPLL) FM chip.
 */

#ifndef __MSX_MUSIC_H
#define __MSX_MUSIC_H

#include <stdbool.h>
#include <stdint.h>

#define MSX_MUSIC_DESCRIPTION "MSX-MUSIC"

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
bool msx_music_present(void);

void msx_music_reset(void);

void msx_music_write_register(const uint8_t reg, const uint8_t value);
void msx_music_write_register_with_wave(const uint8_t reg, const uint8_t value);

#endif /* __MSX_MUSIC_H */