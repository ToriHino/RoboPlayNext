#pragma once

#include <stdint.h>

/* Call once at startup, after MSX device detection */
void player_host_audio_init(void);
void player_host_audio_set_scc_slot(const uint8_t slot);
void player_host_audio_set_sfg_slot(const uint8_t slot);

/* Call before loading each player: clears the pending and active selection */
void player_host_audio_reset(void);

/* Call after the player image is loaded: hooks use_audio_type, binds stubs */
void player_host_audio_bind_player_interface(void);

/*
 * Call once after the player has declared its devices (its use_audio_type()
 * calls): shows the used devices, sets the OPL mode and binds the drivers.
 */
void player_host_audio_apply_selection(void);

