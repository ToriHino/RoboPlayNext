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
#include "visualizer.h"

#include "player_host_audio.h"
#include "player_host_memory.h"
#include "player_host_file.h"
#include "player_host_format_detect.h"

#include "config.h"
#include "page_mapping.h"
#include "dialog.h"

#define g_player_name ((char *) 0xC000)

const char *g_extension;

MSX_DEVICES_AVAILABILITY g_msx_devices_availability = {0};

#define PLAYER_HOST_INFO_SIZE 128

/* Fixed buffers in the free 0xC000-0xCFFF area (always visible in page 3) */
#define PLAYER_HOST_BUF_BASE 0xC000

#define PLAYER_HOST_INFO_ADDR        (PLAYER_HOST_BUF_BASE)
#define PLAYER_HOST_TITLE_ADDR       (PLAYER_HOST_INFO_ADDR + PLAYER_HOST_INFO_SIZE)
#define PLAYER_HOST_AUTHOR_ADDR      (PLAYER_HOST_TITLE_ADDR + PLAYER_HOST_INFO_SIZE)
#define PLAYER_HOST_DESCRIPTION_ADDR (PLAYER_HOST_AUTHOR_ADDR + PLAYER_HOST_INFO_SIZE)
#define PLAYER_HOST_BUF_END          (PLAYER_HOST_DESCRIPTION_ADDR + PLAYER_HOST_INFO_SIZE)

static __at(PLAYER_HOST_INFO_ADDR) char g_player_info[PLAYER_HOST_INFO_SIZE];
static __at(PLAYER_HOST_TITLE_ADDR) char g_song_title[PLAYER_HOST_INFO_SIZE];
static __at(PLAYER_HOST_AUTHOR_ADDR) char g_song_author[PLAYER_HOST_INFO_SIZE];
static __at(PLAYER_HOST_DESCRIPTION_ADDR) char g_song_description[PLAYER_HOST_INFO_SIZE];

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

static const char *song_extension(const char *song_name)
{
  uint8_t found = strlen(song_name) - 1;
  while (song_name[found] != '.' && found > 0)
    found--;
  return &song_name[found + 1];
}

static void find_player_name(const char *song_name, const char *extension_override)
{
  uint8_t  found;
  uint16_t path_length;
  uint16_t player_path_length;

  g_extension = extension_override ? extension_override : song_extension(song_name);

  // For the MUS format there are two players, determine which to choose
  if (!strcmp(g_extension, "MUS"))
  {
    g_extension = mus_is_sidplayer(song_name) ? "MUS_SID" : "MUS_FAC";
  }

  // Now get the full path of the application
  g_player_name[0] = '\0';
  if (!dos2_get_env("PROGRAM", g_player_name, DOS2_MAX_PATH_SIZE))
  {
    found = strlen(g_player_name) - 1;
    while (g_player_name[found] != '\\' && g_player_name[found] != ':' && found > 0)
      found--;
    if (found) g_player_name[found + 1] = '\0';
  }

  // Place player binaries in the PLAYERS folder beside the application
  path_length        = strlen(g_player_name);
  player_path_length = sizeof("PLAYERS\\") - 1 + strlen(g_extension) + sizeof(".PLY") - 1;
  if (path_length + player_path_length >= DOS2_MAX_PATH_SIZE) dos2_terminate(_INTER);

  strcat(g_player_name, "PLAYERS\\");
  strcat(g_player_name, g_extension);

  // Additional check for MID player
  if (g_config.external_midi && !strcmp(g_extension, "MID")) strcat(g_player_name, "_EXT");

  strcat(g_player_name, ".PLY");
}

/* float refresh rate -> 0.1 Hz units, without the float library.
   Returns 0 for <= 0, NaN, Inf or < 1 Hz; clamps at 65535. */
static uint16_t rate_to_deci_hz(float rate)
{
  union
  {
    float    f;
    uint32_t u;
  } v;
  uint32_t m;
  uint8_t  ex, shift;

  v.f = rate;
  if (v.u >> 31) return 0;             /* negative */
  ex = (uint8_t) (v.u >> 23);          /* biased exponent */
  if (ex < 127 || ex == 255) return 0; /* < 1 Hz, Inf, NaN */
  if (ex >= 127 + 13) return 0xFFFF;   /* >= 8192 Hz */

  shift = 23 + 127 - ex;                   /* 23 - (ex - 127), 11..23 */
  m     = (v.u & 0x7FFFFFUL) | 0x800000UL; /* 1.mantissa */
  m     = (m << 3) + (m << 1);             /* * 10, fits in 28 bits */
  m += 1UL << (shift - 1);                 /* round */
  while (shift--)
    m >>= 1;
  return (m > 0xFFFF) ? 0xFFFF : (uint16_t) m;
}

static void player_host_set_refresh_rate(uint16_t deci_hz)
{
  if (deci_hz == 0) deci_hz = 500; /* default 50 Hz */
  timers_set_refresh(deci_hz);
  vis_set_rate(deci_hz);
}

static void player_host_update_refresh_rate(void)
{
  uint16_t rate = rate_to_deci_hz(g_player_interface->get_refresh_rate());
  page_mapping_restore_application_pages();
  player_host_set_refresh_rate(rate);
  page_mapping_activate_player_pages();
}

void player_host_init_refresh_rate(void)
{
  page_mapping_activate_player_pages();
  uint16_t rate = rate_to_deci_hz(g_player_interface->get_refresh_rate());
  page_mapping_restore_application_pages();
  player_host_set_refresh_rate(rate);
}

static char *player_host_copy_player_string(char *destination, const char *source)
{
  uint8_t copied = 0;

  if (!source) return 0;

  while (copied < PLAYER_HOST_INFO_SIZE - 1 && source[copied])
  {
    destination[copied] = source[copied];
    copied++;
  }
  destination[copied] = '\0';

  return destination;
}

void player_host_set_message(const char *text)
{
  char *result = player_host_copy_player_string(g_player_info, text);
  page_mapping_restore_application_pages();
  dialog_draw_song_description(result);
  page_mapping_activate_player_pages();
}

char *player_host_get_player_info(void)
{
  page_mapping_activate_player_pages();
  char *result =
      player_host_copy_player_string(g_player_info, g_player_interface->get_player_info());
  page_mapping_restore_application_pages();
  return result;
}

char *player_host_get_song_title(void)
{
  page_mapping_activate_player_pages();
  char *result = player_host_copy_player_string(g_song_title, g_player_interface->get_song_title());
  page_mapping_restore_application_pages();
  return result;
}

char *player_host_get_song_author(void)
{
  page_mapping_activate_player_pages();
  char *result =
      player_host_copy_player_string(g_song_author, g_player_interface->get_song_author());
  page_mapping_restore_application_pages();
  return result;
}

char *player_host_get_song_description(void)
{
  page_mapping_activate_player_pages();
  char *result = player_host_copy_player_string(g_song_description,
                                                g_player_interface->get_song_description());
  page_mapping_restore_application_pages();
  return result;
}

void player_host_rewind(const uint8_t subsong)
{
  page_mapping_activate_player_pages();
  g_player_interface->rewind(subsong);
  page_mapping_restore_application_pages();
}

bool player_host_update(void)
{
  page_mapping_activate_player_pages();
  bool updated = g_player_interface->update();
  page_mapping_restore_application_pages();
  return updated;
}

bool player_host_load_player(const char *const song_name)
{
  const char *mapped_extension = config_find_extension_player(song_extension(song_name));

  /* First choice: the player matching the song's own extension */
  find_player_name(song_name, 0);

  if (mapped_extension && !player_host_file_exists(g_player_name))
  {
    /* Second choice: the extension override */
    find_player_name(song_name, mapped_extension);

    /* Neither exists: go back to the original, so that name is reported */
    if (!player_host_file_exists(g_player_name)) find_player_name(song_name, 0);
  }

  dialog_start_loading_status("Loading player: ", g_player_name);

  // Map player pages while loading and configuring the player
  page_mapping_activate_player_pages();

  bool result = false;

  if (dos2_open(O_RDONLY, g_player_name) == _OK)
  {
    uint16_t bytes_read = 0;

    result = dos2_read(PLAYER_BASE, MAX_PLAYER_SIZE, &bytes_read) == _OK;

    // Always close, also when the read failed
    if (dos2_close() != _OK) result = false;
  }

  // Check the signature of the loaded player binary
  if (result && memcmp(PLAYER_BASE, PLAYER_SIGNATURE, sizeof(PLAYER_SIGNATURE) - 1))
  {
    result = false;
  }

  page_mapping_restore_application_pages();
  dialog_finish_loading_status(result);

  // Bind the player interface to the RoboPlay framework
  if (result)
  {
    page_mapping_activate_player_pages();

    player_host_memory_bind_player_interface();
    player_host_audio_bind_player_interface();
    player_host_file_bind_player_interface();

    g_player_interface->update_refresh_rate = player_host_update_refresh_rate;
    g_player_interface->set_message         = player_host_set_message;

    page_mapping_restore_application_pages();
  }

  return result;
}

bool player_host_load_song(const char *const song_name)
{
  // First ask the player to load the song
  page_mapping_activate_player_pages();
  bool result = g_player_interface->load(song_name);
  page_mapping_restore_application_pages();

  if (result)
  {
    // Show the used audio devices as requested by the player
    player_host_audio_show_used_devices();
  }

  return result;
}