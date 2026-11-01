#ifndef __PLAYER_HOST_MEMORY
#define __PLAYER_HOST_MEMORY

#include <stdint.h>

#define MAPPER_MAX_SEGMENTS 255

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
void player_host_memory_bind_player_interface(void);

uint8_t player_host_memory_allocate_segment(void);
void player_host_memory_activate_segment(const uint8_t index);
void player_host_memory_free_segments(void);
void player_host_memory_set_song_page_in_use(uint8_t in_use);

#endif /* __PLAYER_HOST_MEMORY */
