#pragma once

#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
void player_host_audio_bind_player_interface(void);

/* Call once at startup, after MSX device detection */
void player_host_audio_init(void);

/* Call before loading each player: clears the pending and active selection */
void player_host_audio_reset(void);

/*
 * Call once after the player has declared its devices (its use_audio_type()
 * calls): shows the used devices, sets the OPL mode and binds the drivers.
 */
void player_host_audio_apply_selection(void);

