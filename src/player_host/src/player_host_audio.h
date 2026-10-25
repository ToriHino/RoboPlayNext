#ifndef __PLAYER_HOST_AUDIO
#define __PLAYER_HOST_AUDIO

#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */

/*
 * Call after the player image has been loaded: installs use_audio_type() in
 * the player interface and binds the drivers of the current selection
 * (stubs after a reset). From then on every use_audio_type() call selects
 * and binds its device immediately.
 */
void player_host_audio_bind_player_interface(void);

/* Call once at startup, after MSX device detection */
void player_host_audio_init(void);

/* Call before loading each player: clears the selection */
void player_host_audio_reset(void);

/*
 * Call once after the player has declared its devices (its use_audio_type()
 * calls): shows the devices that are in use. Selection, OPL mode and driver
 * binding have already happened during those calls.
 */
void player_host_audio_show_used_devices(void);

#endif /* __PLAYER_HOST_AUDIO */