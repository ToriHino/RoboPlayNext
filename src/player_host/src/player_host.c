/*
 * player_host.c - Handles the player environment
 *
 * Loads a player and binds the player interface to the RoboPlay framework.
 */

#include <string.h>

#include "dos2_functions.h"

#include "player_interface.h"

#include "msx_devices.h"
#include "timers.h"

#include "player_host_audio.h"
#include "player_host_memory.h"
#include "player_host_file_stream.h"

char * g_player_name = 0xD000;
const char * g_extension;

MSX_DEVICES_AVAILABILITY g_msx_devices_availability = { 0 };

void player_host_init(void)
{
  // Detect MSX devices present
  msx_devices_probe_and_reset(&g_msx_devices_availability);

  // Initialize the host audio part
  player_host_audio_init();
}

void player_host_reset(void)
{
  msx_devices_reset(&g_msx_devices_availability);

  player_host_memory_free_segments();
  player_host_stream_reset();
  player_host_audio_reset();
}

static void find_player_name(const char* const song_name)
{
  // First find the extension
  uint8_t found = strlen(song_name) - 1;
  while(song_name[found] != '.' && found > 0) found--;
  g_extension = &song_name[found + 1];

  // Now get the full path of the application
  g_player_name[0] = '\0';
  if(!dos2_get_env("PROGRAM", g_player_name, 64))
  {
    found = strlen(g_player_name) - 1;
    while(g_player_name[found] != '\\' && g_player_name[found] != ':' && found > 0) found--;
    if(found) g_player_name[found + 1] = '\0';
  }

  // And finally complete the full player name
  strcat(g_player_name, g_extension);
  strcat(g_player_name, ".PLY");
}

static void player_host_update_refresh_rate(void)
{
  /* Configure timers to the player's requested refresh */
  float rate = g_player_interface->get_refresh_rate();
  timers_set_refresh(rate);
}

void player_host_load_player(const char* const song_name)
{
  find_player_name(song_name);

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
  player_host_file_stream_bind_player_interface();
  player_host_memory_bind_player_interface();
  player_host_audio_bind_player_interface();

  g_player_interface->update_refresh_rate = player_host_update_refresh_rate;
}

void player_host_load_song(const char* const song_name)
{
  // First ask the player to load the song
  g_player_interface->load(song_name);

  // Activate the used audio devices by the loaded song
  player_host_audio_apply_selection();

  /* Set initial refresh rate for the player */
  player_host_update_refresh_rate();
}