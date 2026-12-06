/*
 * player_host_audio_internal.h - State shared between player_host_audio.c and
 * player_host_audio_setup.c. Not part of the public host audio API.
 *
 * Include after player_host_audio_backend.h and player_host_audio.h, which
 * define the types used below.
 */
 
#ifndef __PLAYER_HOST_AUDIO_INTERNAL_H
#define __PLAYER_HOST_AUDIO_INTERNAL_H
 
#include <stdbool.h>
 
extern PLAYER_HOST_AUDIO_SELECTION     g_audio_selection;
extern PLAYER_HOST_AUDIO_DEVICE_FLAGS  g_device_flags;
extern bool                            g_opl_stereo_active;
extern bool                            g_opl_force_pan;
 
#endif /* __PLAYER_HOST_AUDIO_INTERNAL_H */
 