#include "dos2_functions.h"
#include "dos2_mapper.h"

#include "player_interface.h"

#include "player_host_memory.h"
#include "player_host_file_stream.h"

#define PLAYER_STREAM_BUFFER_SIZE 1024u
#define PLAYER_STREAM_BUFFER ((uint8_t *)0xC000)

#define MAPPER_SEGMENT_SIZE 16384u
#define PLAYER_STREAM_MAX_SEGMENTS 16u

#define MAPPER_PAGE_BASE ((uint8_t *)0x8000)

static bool g_file_open = false;
static uint32_t g_file_position = 0;
static uint32_t g_file_size = 0;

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

// Reset the file stream state, closing any open files and 
// releasing any allocated segments
static void player_host_file_stream_reset_state(void)
{
  g_file_open = false;
  g_file_position = 0;
  g_file_size = 0;

  g_stream_segment_count = 0;
}

// Check if a file exists by attempting to find it using the DOS2 API
bool player_host_file_exists(const char * const file_name)
{
  if (!file_name)
  {
    return false;
  }

  return dos2_find_first(ATTR_NONE, file_name) == _OK;
}

// Open a file for reading and initialize the stream state
void player_host_file_open(const char * const file_name)
{
  if (!file_name)
  {
    return;
  }

  if (g_file_open)
  {
    dos2_close();
    g_file_open = false;
  }

  if (dos2_open(O_RDONLY, file_name) == _OK)
  {
    g_file_open = true;
    g_file_position = 0;
    g_file_size = g_file_info_block.filesize;
  }
}

// Close the currently open file, if any
void player_host_file_close(void)
{
  if (g_file_open)
  {
    dos2_close();
    g_file_open = false;
  }
}

// Seek to a specific position in the file
uint32_t player_host_file_seek(const int32_t offset, const FILE_SEEK whence)
{
  int32_t base = 0;

  if (!g_file_open)
  {
    return g_file_position;
  }

  switch (whence)
  {
    case FILE_SEEK_CURRENT:
      base = (int32_t)g_file_position;
      break;
    case FILE_SEEK_END:
      base = (int32_t)g_file_size;
      break;
    default:
      break;
  }

  int32_t target = base + offset;
  if (target < 0)
  {
    target = 0;
  }

  if (dos2_seek(SEEK_SET, (uint32_t)target) == _OK)
  {
    g_file_position = (uint32_t)target;
  }

  return g_file_position;
}

// Read a specified length of data from the file into the destination buffer
uint16_t player_host_file_read(void * const destination, const uint16_t length)
{
  uint16_t bytes_read = 0;

  if (!destination || !length || !g_file_open)
  {
    return 0;
  }

  if (dos2_read((uint8_t *)destination, length, &bytes_read) == _OK)
  {
    g_file_position += bytes_read;
    return bytes_read;
  }

  return 0;
}

uint16_t player_host_file_read_to_segment(const uint16_t offset, const uint16_t length)
{
  uint16_t bytes_read = 0;

  // TODO: read buffered when not on primary mapper

  if(dos2_read(SONG_BASE + offset, length, &bytes_read) == _OK)
    return bytes_read;

  return 0;
}

// Read a specified length of data from the file into the stream
bool player_host_file_read_to_stream(const uint32_t length)
{
  uint32_t requested;
  uint32_t copied;

  // If the file is not open, we cannot read to the stream
  if (!g_file_open)
  {
    return false;
  }

  // If the requested length is zero, we want to read until the end of the file
  requested = length;
  copied = 0;
  if (requested == 0)
  {
    requested = (g_file_position < g_file_size) ? (g_file_size - g_file_position) : 0;
  }

  // Calculate the needed segment count
  uint8_t segment_count = (uint8_t)((requested + MAPPER_SEGMENT_SIZE - 1u) / MAPPER_SEGMENT_SIZE);
  if (segment_count > PLAYER_STREAM_MAX_SEGMENTS)
  {
    return false;
  }

  // Allocate the required number of segments
  for (uint8_t i = 0; i < segment_count; i++)
  {
    uint8_t index = player_host_memory_allocate_segment();
    g_stream_segment_indexes[g_stream_segment_count] = index;
    g_stream_segment_count++;
  }

  // Read the requested data from the file into the allocated mapper segments
  uint32_t remaining = requested;
  uint32_t total_read = 0;
  for (uint8_t i = 0; i < segment_count; i++)
  {
    const uint16_t chunk_size = (uint16_t)min_u32(MAPPER_SEGMENT_SIZE, requested - total_read);
    uint16_t bytes_read = 0;

    player_host_memory_activate_segment(g_stream_segment_indexes[i]);
    if (dos2_read(MAPPER_PAGE_BASE, chunk_size, &bytes_read) != _OK)
    {
      return false;
    }

    if (!bytes_read)
    {
      break;
    }

    g_file_position += bytes_read;
    remaining -= bytes_read;
    total_read += bytes_read;
  }

  if (!total_read)
  {
    return false;
  }

  // Use the actual number of bytes read as the stream length
  requested = total_read;

  // Restore the original segments after reading the data into the mapper segments
  // TODO: player_host_memory_restore();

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
}

uint8_t player_host_stream_read_u8(void)
{
  if (g_stream_position >= g_stream_length)
  {
    return 0x00;
  }

  uint8_t value = 0x00;

  if (!player_host_map_stream_position(g_stream_position))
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

  if (!player_host_map_stream_position(g_stream_position))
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

  if (!player_host_map_stream_position(position + 1u))
  {
    return low;
  }

  const uint16_t offset = (uint16_t)((position + 1u) % MAPPER_SEGMENT_SIZE);
  return low | (uint16_t)(MAPPER_PAGE_BASE[offset] << 8);
}

// Check if the stream has reached its end, returning true if the current position is 
// at or beyond the stream length
bool player_host_stream_at_end(void)
{
  return g_stream_position >= g_stream_length;
}

// Bind the player interface functions to the global player interface structure
void player_host_file_stream_bind_player_interface(void)
{
  g_player_interface->file_exists = player_host_file_exists;
  g_player_interface->file_open = player_host_file_open;
  g_player_interface->file_close = player_host_file_close;
  g_player_interface->file_seek = player_host_file_seek;
  g_player_interface->file_read = player_host_file_read;
  g_player_interface->file_read_to_segment = player_host_file_read_to_segment;
  g_player_interface->file_read_to_stream = player_host_file_read_to_stream;

  g_player_interface->stream_seek = player_host_stream_seek;
  g_player_interface->stream_read_u8 = player_host_stream_read_u8;
  g_player_interface->stream_read_u16 = player_host_stream_read_u16;
  g_player_interface->stream_peek_u8 = player_host_stream_peek_u8;
  g_player_interface->stream_peek_u16 = player_host_stream_peek_u16;
  g_player_interface->stream_at_end = player_host_stream_at_end;
}
