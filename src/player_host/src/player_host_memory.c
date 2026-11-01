#include "dos2_mapper.h"

#include "player_interface.h"

#include "player_host_memory.h"

static uint16_t g_total_segments = 0;
static uint8_t g_total_segments_initialized = 0;
static uint8_t g_next_free_segment_index = 0;
static uint8_t g_song_page_in_use = 0;
static dos2_mapper_handle_t g_segments[MAPPER_MAX_SEGMENTS];

uint16_t player_host_total_segment_count(void)
{
  uint16_t free_segments = g_total_segments_initialized ? g_total_segments : dos2_mapper_get_free_segments();
  return free_segments + 1;
}

uint16_t player_host_used_segment_count(void)
{
  return g_next_free_segment_index + g_song_page_in_use;
}

uint8_t player_host_memory_allocate_segment(void)
{
  g_segments[g_next_free_segment_index] = dos2_mapper_alloc();
  return g_next_free_segment_index++;
}

void player_host_memory_activate_segment(const uint8_t index)
{ 
  dos2_mapper_put_p2(g_segments[index]);
}

void player_host_memory_free_segments(void)
{
  for (uint8_t i = 0; i < g_next_free_segment_index; i++)
  {
    dos2_mapper_free(g_segments[i]);
  }
  g_next_free_segment_index = 0;
  g_song_page_in_use = 0;
}

void player_host_memory_set_song_page_in_use(uint8_t in_use)
{
  g_song_page_in_use = in_use;
}

// Bind the player interface functions to the global player interface structure
void player_host_memory_bind_player_interface(void)
{
  g_total_segments = dos2_mapper_get_free_segments();
  g_total_segments_initialized = 1;
  g_player_interface->memory_allocate_segment = player_host_memory_allocate_segment;
  g_player_interface->memory_activate_segment = player_host_memory_activate_segment;
}
