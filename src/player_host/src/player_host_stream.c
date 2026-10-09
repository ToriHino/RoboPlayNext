#include "player_interface.h"

#include "player_host_memory.h"
#include "player_host_file.h"
#include "player_host_stream.h"

#define PLAYER_STREAM_BUFFER_SIZE 1024u
#define PLAYER_STREAM_BUFFER ((uint8_t *)0xC000)

#define MAPPER_SEGMENT_SIZE 16384u
#define PLAYER_STREAM_MAX_SEGMENTS 16u

#define MAPPER_PAGE_BASE ((uint8_t *)0x8000)

static uint8_t *g_player_stream_buffer = PLAYER_STREAM_BUFFER;
static uint32_t g_stream_length = 0;
static uint32_t g_stream_position = 0;

static uint8_t g_stream_mapped_segment_index = 0xFF;
static uint8_t g_stream_segment_count = 0;
static uint8_t g_stream_segment_indexes[PLAYER_STREAM_MAX_SEGMENTS];

// Return the minimum of two uint32_t values
static uint32_t min_u32(const uint32_t a, const uint32_t b)
{
  return (a < b) ? a : b;
}

// Reset the stream state, clearing any allocated segments and resetting the stream position
void player_host_stream_reset(void)
{
  g_stream_length = 0;
  g_stream_position = 0;
  g_stream_segment_count = 0;
  g_stream_mapped_segment_index = 0xFF;
}

// Map the current stream position to the appropriate mapper segment
static bool player_host_map_stream_position(const uint32_t position)
{
  if (position >= g_stream_length)
  {
    return false;
  }

  const uint8_t segment_index = (uint8_t)(position / MAPPER_SEGMENT_SIZE);
  if (segment_index >= g_stream_segment_count)
  {
    return false;
  }

  if (segment_index != g_stream_mapped_segment_index)
  {
    player_host_memory_activate_segment(g_stream_segment_indexes[segment_index]);
    g_stream_mapped_segment_index = segment_index;
  }

  return true;
}

// Read a specified length of data from the file into the stream
bool player_host_stream_read_from_file(const uint32_t length)
{
  // If the file is not open, we cannot read to the stream
  if (!player_host_file_is_open())
  {
    return false;
  }

  // If the requested length is zero, we want to read until the end of the file
  uint32_t requested = length;
  uint32_t copied = 0;
  uint32_t position = player_host_file_get_position();
  if (requested == 0)
  {
    uint32_t size = player_host_file_get_size();
    requested = (position < size) ? (size - position) : 0;
  }

  // Calculate the needed segment count
  g_stream_segment_count = (uint8_t)((requested + MAPPER_SEGMENT_SIZE - 1u) / MAPPER_SEGMENT_SIZE);
  if (g_stream_segment_count > PLAYER_STREAM_MAX_SEGMENTS)
  {
    return false;
  }

  // Read the requested data from the file into the allocated mapper segments
  uint32_t remaining = requested;
  uint32_t total_read = 0;
  for (uint8_t i = 0; i < g_stream_segment_count; i++)
  {
    const uint16_t chunk_size = (uint16_t)min_u32(MAPPER_SEGMENT_SIZE, requested - total_read);
    uint16_t bytes_read = 0;

    // Allocate and activated a new segments
    g_stream_segment_indexes[i] = player_host_memory_allocate_segment();
    player_host_memory_activate_segment(g_stream_segment_indexes[i]);

    // Read a chunk of data from the file into the mapper segment
    bytes_read = player_host_file_read(MAPPER_PAGE_BASE, chunk_size);

    if (!bytes_read)
    {
      break;
    }

    remaining -= bytes_read;
    total_read += bytes_read;
  }

  if (!total_read)
  {
    return false;
  }

  // Use the actual number of bytes read as the stream length
  requested = total_read;

  // Initialize the stream state
  g_stream_length = requested;
  g_stream_position = 0;
  g_stream_mapped_segment_index = 0xFF;

  return true;
}

// Seek to a specific position in the stream
void player_host_stream_seek(uint32_t position)
{
  g_stream_position = min_u32(position, g_stream_length);
  g_stream_mapped_segment_index = 0xFF;
  player_host_map_stream_position(g_stream_position);
}

uint8_t player_host_stream_read_u8(void)
{
  if (g_stream_position >= g_stream_length)
  {
    return 0x00;
  }

  uint8_t value = 0x00;

  if ((g_stream_position % MAPPER_SEGMENT_SIZE) == 0 &&
      !player_host_map_stream_position(g_stream_position))
  {
    return 0x00;
  }

  const uint16_t offset = (uint16_t)(g_stream_position % MAPPER_SEGMENT_SIZE);
  value = MAPPER_PAGE_BASE[offset];

  g_stream_position++;
  return value;
}

// Read a 16-bit unsigned integer from the stream in little-endian order
uint16_t player_host_stream_read_u16(void)
{
  const uint16_t low = player_host_stream_read_u8();
  const uint16_t high = player_host_stream_read_u8();
  return low | (uint16_t)(high << 8);
}

// Peek a 8-bit unsigned integer from the stream without advancing the stream position
uint8_t player_host_stream_peek_u8(void)
{
  if (g_stream_position >= g_stream_length)
  {
    return 0x00;
  }

  if ((g_stream_position % MAPPER_SEGMENT_SIZE) == 0 &&
      !player_host_map_stream_position(g_stream_position))
  {
    return 0x00;
  }

  const uint16_t offset = (uint16_t)(g_stream_position % MAPPER_SEGMENT_SIZE);
  return MAPPER_PAGE_BASE[offset];
}

// Peek a 16-bit unsigned integer from the stream without advancing the stream position
uint16_t player_host_stream_peek_u16(void)
{
  const uint32_t position = g_stream_position;
  const uint16_t low = player_host_stream_peek_u8();

  if ((position + 1u) >= g_stream_length)
  {
    return low;
  }

  const uint8_t current_segment_index = (uint8_t)(position / MAPPER_SEGMENT_SIZE);
  const uint8_t next_segment_index = (uint8_t)((position + 1u) / MAPPER_SEGMENT_SIZE);
  if (next_segment_index != current_segment_index &&
      !player_host_map_stream_position(position + 1u))
  {
    return low;
  }

  const uint16_t offset = (uint16_t)((position + 1u) % MAPPER_SEGMENT_SIZE);
  const uint16_t value = low | (uint16_t)(MAPPER_PAGE_BASE[offset] << 8);
  if (next_segment_index != current_segment_index)
  {
    player_host_map_stream_position(position);
  }

  return value;
}

// Check if the stream has reached its end, returning true if the current position is 
// at or beyond the stream length
bool player_host_stream_at_end(void)
{
  return g_stream_position >= g_stream_length;
}

// Bind the player interface functions to the global player interface structure
void player_host_stream_bind_player_interface(void)
{
  g_player_interface->stream_read_from_file = player_host_stream_read_from_file;

  g_player_interface->stream_seek = player_host_stream_seek;
  g_player_interface->stream_read_u8 = player_host_stream_read_u8;
  g_player_interface->stream_read_u16 = player_host_stream_read_u16;
  g_player_interface->stream_peek_u8 = player_host_stream_peek_u8;
  g_player_interface->stream_peek_u16 = player_host_stream_peek_u16;
  g_player_interface->stream_at_end = player_host_stream_at_end;
}
