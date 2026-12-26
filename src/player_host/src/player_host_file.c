#include <string.h>

#include "dos2_functions.h"
#include "framework_path.h"

#include "player_interface.h"

#include "player_host_memory.h"
#include "player_host_file.h"
#include "page_mapping.h"
#include "dialog.h"

#define READ_BUFFER      ((uint8_t *) WORKING_BUFFER)
#define READ_BUFFER_SIZE WORKING_BUFFER_SIZE

static bool     g_file_open     = false;
static uint32_t g_file_position = 0;
static uint32_t g_file_size     = 0;
static char     g_loading_filename[DOS2_MAX_PATH_SIZE];

// Check if a file exists by attempting to find it using the DOS2 API
bool player_host_file_exists(const char *const file_name)
{
  if (!file_name)
  {
    return false;
  }

  return dos2_find_first(ATTR_NONE, file_name) == _OK;
}

// Open a file for reading
void player_host_file_open(const char *const file_name)
{
  uint8_t filename_length = 0;

  if (g_file_open)
  {
    dos2_close();
    g_file_open = false;
    page_mapping_restore_application_pages();
    page_mapping_activate_player_pages();
  }

  if (file_name)
  {
    while (filename_length < sizeof(g_loading_filename) - 1 && file_name[filename_length])
    {
      g_loading_filename[filename_length] = file_name[filename_length];
      filename_length++;
    }
  }
  g_loading_filename[filename_length] = '\0';

  page_mapping_restore_application_pages();
  dialog_start_loading_status("Loading: ", g_loading_filename);
  page_mapping_activate_player_pages();

  if (dos2_open(O_RDONLY, g_loading_filename) == _OK)
  {
    g_file_open     = true;
    g_file_position = 0;
    g_file_size     = g_file_info_block.filesize;
  }
  else
  {
    page_mapping_restore_application_pages();
    dialog_finish_loading_status(false);
    page_mapping_activate_player_pages();
  }
}

// Open a file from the RoboPlay framework directory for reading
void player_host_file_open_from_framework(const char *const filename)
{
  char filename_copy[DOS2_MAX_PATH_SIZE];
  char full_path[DOS2_MAX_PATH_SIZE];

  strcpy(filename_copy, filename);

  page_mapping_restore_application_pages();

  if (framework_path_build(full_path, "DATA\\", filename_copy))
  {
    player_host_file_open(full_path);
  }

  page_mapping_activate_player_pages();
}

// Return if there is currently a file open
bool player_host_file_is_open(void)
{
  return g_file_open;
}

// Return size of currently opened file
uint32_t player_host_file_get_size(void)
{
  return g_file_size;
}

// Return current position within opened file
uint32_t player_host_file_get_position(void)
{
  return g_file_position;
}

// Close the currently open file, if any
void player_host_file_close(void)
{
  if (g_file_open)
  {
    dos2_close();
    g_file_open = false;
    page_mapping_restore_application_pages();
    dialog_finish_loading_status(true);
    page_mapping_activate_player_pages();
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
    base = (int32_t) g_file_position;
    break;
  case FILE_SEEK_END:
    base = (int32_t) g_file_size;
    break;
  default:
    break;
  }

  int32_t target = base + offset;
  if (target < 0)
  {
    target = 0;
  }

  if (dos2_seek(SEEK_SET, (uint32_t) target) == _OK)
  {
    g_file_position = (uint32_t) target;
  }

  return g_file_position;
}

// Read a specified length of data from the file into the destination buffer
uint16_t player_host_file_read(void *const destination, const uint16_t length)
{
  uint16_t bytes_read = 0;

  if (!destination || !length || !g_file_open)
  {
    return 0;
  }

  if (dos2_read((uint8_t *) destination, length, &bytes_read) == _OK)
  {
    g_file_position += bytes_read;
    return bytes_read;
  }

  return 0;
}

// Read file data into the currently active song data segment at SONG_BASE + offset.
// On the primary segment this reads directly. On other mapper segments the data
// goes through READ_BUFFER first, since DOS2 can't read into non-primary segments.
// The length is clamped to the end of the segment. Returns the bytes read.
uint16_t player_host_file_read_to_segment(const uint16_t offset, const uint16_t length)
{
  uint16_t total      = 0;
  uint16_t remaining  = length;
  uint16_t bytes_read = 0;

  if (!g_file_open || !length || offset >= SONG_DATA_SIZE)
  {
    return 0;
  }

  // Never write past the end of the segment
  if (remaining > SONG_DATA_SIZE - offset)
  {
    remaining = SONG_DATA_SIZE - offset;
  }

  if (player_host_memory_is_primary_segment_active())
  {
    if (dos2_read(SONG_BASE + offset, remaining, &bytes_read) == _OK)
    {
      g_file_position += bytes_read;
      return bytes_read;
    }
    return 0;
  }

  while (remaining > 0)
  {
    const uint16_t chunk = (remaining < READ_BUFFER_SIZE) ? remaining : READ_BUFFER_SIZE;

    bytes_read = 0;
    if (dos2_read(READ_BUFFER, chunk, &bytes_read) != _OK || bytes_read == 0)
    {
      break;
    }

    memcpy(SONG_BASE + offset + total, READ_BUFFER, bytes_read);

    g_file_position += bytes_read;
    total += bytes_read;
    remaining -= bytes_read;

    // Short read means end of file
    if (bytes_read < chunk)
    {
      break;
    }
  }

  return total;
}

// Bind the player interface functions to the global player interface structure
void player_host_file_bind_player_interface(void)
{
  g_player_interface->file_exists              = player_host_file_exists;
  g_player_interface->file_open                = player_host_file_open;
  g_player_interface->file_open_from_framework = player_host_file_open_from_framework;
  g_player_interface->file_close               = player_host_file_close;
  g_player_interface->file_seek                = player_host_file_seek;
  g_player_interface->file_read                = player_host_file_read;

  g_player_interface->file_read_to_segment = player_host_file_read_to_segment;
}
