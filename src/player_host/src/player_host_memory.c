#include "dos2_mapper.h"

#include "player_interface.h"

#include "player_host_memory.h"

static uint16_t             g_total_segments          = 0;
static uint8_t              g_player_memory_active    = 0;
static uint16_t             g_next_segment_index      = 1;
static uint8_t              g_allocated_segment_count = 0;
static uint8_t              g_active_segment          = 0;
static dos2_mapper_handle_t g_segments[MAPPER_MAX_SEGMENTS];

uint16_t player_host_total_segment_count(void)
{
  uint16_t free_segments =
      g_player_memory_active ? g_total_segments : dos2_mapper_get_free_segments();
  return free_segments + 1;
}

uint16_t player_host_used_segment_count(void)
{
  return g_allocated_segment_count + g_player_memory_active;
}

uint8_t player_host_memory_get_initial_segment(void)
{
  return 0;
}

uint8_t player_host_memory_allocate_segment(void)
{
  // Returns 0 on failure: index 0 is the initial segment, never a new one
  if (g_next_segment_index >= MAPPER_MAX_SEGMENTS)
  {
    return 0;
  }

  const dos2_mapper_handle_t handle = dos2_mapper_alloc();
  if (handle == 0xFFFF)
  {
    return 0;
  }

  const uint8_t index = (uint8_t) g_next_segment_index++;
  g_segments[index]   = handle;
  g_allocated_segment_count++;
  return index;
}

void player_host_memory_activate_segment(const uint8_t index)
{
  g_active_segment = index;
  dos2_mapper_put_p2(g_segments[g_active_segment]);
}

bool player_host_memory_is_primary_segment_active(void)
{
  return MAPPER_SLOT(g_segments[g_active_segment]) == dos2_mapper_get_primary_slot();
}

void player_host_memory_free_segments(void)
{
  for (uint16_t i = 1; i < g_next_segment_index; i++)
  {
    dos2_mapper_free(g_segments[i]);
  }
  g_next_segment_index      = 1;
  g_allocated_segment_count = 0;
  g_player_memory_active    = 0;
}

// Bind the player interface functions to the global player interface structure
void player_host_memory_bind_player_interface(void)
{
  g_total_segments                               = dos2_mapper_get_free_segments();
  g_player_memory_active                         = 1;
  g_segments[0]                                  = dos2_mapper_get_p2();
  g_next_segment_index                           = 1;
  g_allocated_segment_count                      = 0;
  g_player_interface->memory_get_initial_segment = player_host_memory_get_initial_segment;
  g_player_interface->memory_allocate_segment    = player_host_memory_allocate_segment;
  g_player_interface->memory_activate_segment    = player_host_memory_activate_segment;
}