/*
 * player_host.c - Handles the player environment
 *
 * Loads a player and binds the player interface to the RoboPlay framework.
 */

#include <string.h>

#include "dos2_functions.h"
#include "dos2_mapper.h"

#include "player_interface.h"

#include "msx_devices.h"
#include "timers.h"

#include "player_host_audio.h"
#include "player_host_memory.h"
#include "player_host_file.h"
#include "player_host_stream.h"

#include "page_mapping.h"

char * g_player_name = 0xD000;
const char * g_extension;

#define PLAYER_PATH_SIZE 64

dos2_mapper_handle_t g_player_segment;

MSX_DEVICES_AVAILABILITY g_msx_devices_availability = { 0 };

static void player_host_probe_devices_in_code_page_1(void *context)
{
  msx_devices_probe_and_reset((MSX_DEVICES_AVAILABILITY *)context);
}

static void player_host_reset_devices_in_code_page_1(void *context)
{
  msx_devices_reset((MSX_DEVICES_AVAILABILITY *)context);
}

void player_host_init(void)
{
  // Detect MSX devices present
  page_mapping_run_on_p1(player_host_probe_devices_in_code_page_1, &g_msx_devices_availability);

  // Initialize the host audio part
  player_host_audio_init();

  // Allocate a segment to use for the player
  g_player_segment = dos2_mapper_alloc();
}

void player_host_reset(void)
{
  page_mapping_restore_default_page_2();
  player_host_stream_reset();
  page_mapping_run_on_p1(player_host_reset_devices_in_code_page_1, &g_msx_devices_availability);

  player_host_memory_free_segments();
  player_host_audio_reset();
}

static void find_player_name(const char* const song_name)
{
  uint16_t path_length;
  uint16_t player_path_length;

  // First find the extension
  uint8_t found = strlen(song_name) - 1;
  while(song_name[found] != '.' && found > 0) found--;
  g_extension = &song_name[found + 1];

  // Now get the full path of the application
  g_player_name[0] = '\0';
  if(!dos2_get_env("PROGRAM", g_player_name, PLAYER_PATH_SIZE))
  {
    found = strlen(g_player_name) - 1;
    while(g_player_name[found] != '\\' && g_player_name[found] != ':' && found > 0) found--;
    if(found) g_player_name[found + 1] = '\0';
  }

  // Place player binaries in the PLAYERS folder beside the application
  path_length = strlen(g_player_name);
  player_path_length = sizeof("PLAYERS\\") - 1 + strlen(g_extension) + sizeof(".PLY") - 1;
  if(path_length + player_path_length >= PLAYER_PATH_SIZE)
    dos2_terminate(_INTER);

  strcat(g_player_name, "PLAYERS\\");
  strcat(g_player_name, g_extension);
  strcat(g_player_name, ".PLY");
}

void player_host_update_refresh_rate(void)
{
  /* Configure timers to the player's requested refresh */
  float rate = g_player_interface->get_refresh_rate();
  if(rate <= 0.0f || rate != rate)
    rate = 50.0f;

  timers_set_refresh(rate);
}

char *player_host_get_player_info(void)
{
  return g_player_interface->get_player_info();
}

char *player_host_get_song_title(void)
{
  return g_player_interface->get_song_title();
}

char *player_host_get_song_author(void)
{
  return g_player_interface->get_song_author();
}

void player_host_rewind(const uint8_t subsong)
{
  g_player_interface->rewind(subsong);
}

bool player_host_update(void)
{
  return g_player_interface->update();
}

void player_host_load_player(const char* const song_name)
{
  find_player_name(song_name);

  // Activate the player segment
  dos2_mapper_put_p1(g_player_segment);

  // Load the player binary into memory
  uint16_t bytes_read;
  if(dos2_open(0, g_player_name) || dos2_read(PLAYER_BASE, MAX_PLAYER_SIZE, &bytes_read) || dos2_close())
  {
    dos2_terminate(_INTER);
  }

  // Check the signature of the loaded player binary
  if(memcmp(PLAYER_BASE, PLAYER_SIGNATURE, sizeof(PLAYER_SIGNATURE) - 1))
  {
    dos2_terminate(_INTER);
  }

  // Bind the player interface to the RoboPlay framework
  player_host_memory_bind_player_interface();
  player_host_audio_bind_player_interface();
  player_host_file_bind_player_interface();
  player_host_stream_bind_player_interface();

  g_player_interface->update_refresh_rate = player_host_update_refresh_rate;
}

void player_host_load_song(const char* const song_name)
{
  // First ask the player to load the song
  g_player_interface->load(song_name);

  // Show the used audio devices as requested by the player
  player_host_audio_show_used_devices();
}