/*
 * player_host_init.c - Handles the initialization player environment
 *
 * Initializes and resets the player host environment
 */

#pragma codeseg CODE_PAGE_1

#include "msx_devices.h"

#include "player_host_audio.h"
#include "player_host_memory.h"

#include "page_mapping.h"

MSX_DEVICES_AVAILABILITY g_msx_devices_availability = {0};

void player_host_init(void)
{
  // Detect MSX devices present
  msx_devices_probe(&g_msx_devices_availability);

  // Reset all detected devices
  msx_devices_reset(&g_msx_devices_availability);

  // Initialize the host audio part
  player_host_audio_init();
}

void player_host_reset(void)
{
  msx_devices_reset(&g_msx_devices_availability);

  page_mapping_reset_player_data_page();
  player_host_memory_free_segments();
  player_host_audio_reset();
}
