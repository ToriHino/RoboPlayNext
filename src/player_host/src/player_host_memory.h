#ifndef __PLAYER_HOST_MEMORY
#define __PLAYER_HOST_MEMORY

#include <stdint.h>

#define MAPPER_MAX_SEGMENTS 255

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
void player_host_memory_bind_player_interface(void);

uint8_t player_host_memory_get_initial_segment(void);
uint8_t player_host_memory_allocate_segment(void);
bool    player_host_memory_is_primary_segment_active(void);
void    player_host_memory_activate_segment(const uint8_t index);
void    player_host_memory_free_segments(void);

#endif /* __PLAYER_HOST_MEMORY */
