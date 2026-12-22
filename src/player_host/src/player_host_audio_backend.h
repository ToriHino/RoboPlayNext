#ifndef __PLAYER_HOST_AUDIO_BACKEND_H
#define __PLAYER_HOST_AUDIO_BACKEND_H

#include "player_interface.h"
#include "player_host_audio_types.h"

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
void player_host_audio_configure_backend(const AUDIO_TYPE                            type,
                                         const PLAYER_HOST_AUDIO_DEVICE_FLAGS *const flags,
                                         PLAYER_HOST_AUDIO_SELECTION *const          selection);

#endif /* __PLAYER_HOST_AUDIO_BACKEND_H */