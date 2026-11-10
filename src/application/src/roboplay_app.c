/* 
 * RoboPlay application
 */

#include "dos2_mapper.h"

#include "keyboard.h"
#include "page_mapping.h"

#include "dialog.h"
#include "player_interface.h"
#include "player_host_audio_types.h"
#include "vis_core.h"
#include "timers.h"
#include "player_host.h"

#define PLAYER_DIALOG_TEXT_SIZE 70
#define PLAYER_DIALOG_DESCRIPTION_SIZE 128
#define AUDIO_TYPE_BIT(type)   ((uint16_t)1 << (type))

static uint8_t keys[KBD_NUM_ROWS];

// Resident buffer for the dialog-selected path
char g_dialog_selected_path[DIALOG_SELECTED_PATH_SIZE] = { 0 };


typedef struct
{
  char player[PLAYER_DIALOG_TEXT_SIZE];
  char title[PLAYER_DIALOG_TEXT_SIZE];
  char author[PLAYER_DIALOG_TEXT_SIZE];
  char description[PLAYER_DIALOG_DESCRIPTION_SIZE];
} ROBOPLAY_APP_PLAYER_INFO;

static ROBOPLAY_APP_PLAYER_INFO g_player_dialog_info;

/* ------------------------------------------------------------------ */
/* roboplay_app_draw_memory_info                                      */
/*                                                                    */
/* Draw memory information in the dialog                              */
/* ------------------------------------------------------------------ */
static void roboplay_app_draw_memory_info(void)
{
  dialog_draw_memory_info(player_host_total_segment_count() * 16,
                          player_host_used_segment_count() * 16);
}

/* ------------------------------------------------------------------ */
/* roboplay_app_copy_dialog_text                                      */
/*                                                                    */
/* Copy a string into a dialog text buffer, ensuring it is            */
/* null-terminated.                                                   */
/* ------------------------------------------------------------------ */
static void roboplay_app_copy_dialog_text(char *destination, uint8_t destination_size, const char *source)
{
  uint8_t copied = 0;

  if (source && destination_size)
  {
    while (copied < destination_size - 1 && source[copied])
    {
      destination[copied] = source[copied];
      copied++;
    }
  }

  destination[copied] = '\0';
}

/* ------------------------------------------------------------------ */
/* roboplay_app_show_player_info                                      */
/*                                                                    */
/* Display player information in the dialog                           */
/* ------------------------------------------------------------------ */
static void roboplay_app_show_player_info(void)
{
  // Copy player information into the dialog buffers
  roboplay_app_copy_dialog_text(g_player_dialog_info.player, sizeof(g_player_dialog_info.player), player_host_get_player_info());
  roboplay_app_copy_dialog_text(g_player_dialog_info.title, sizeof(g_player_dialog_info.title), player_host_get_song_title());
  roboplay_app_copy_dialog_text(g_player_dialog_info.author, sizeof(g_player_dialog_info.author), player_host_get_song_author());
  roboplay_app_copy_dialog_text(g_player_dialog_info.description, sizeof(g_player_dialog_info.description), player_host_get_song_description());

  // Draw the player information in the dialog
  dialog_draw_player_info(g_player_dialog_info.player, g_player_dialog_info.title, g_player_dialog_info.author);
  dialog_draw_song_description(g_player_dialog_info.description);

  // Update memory info after loading a new song
  roboplay_app_draw_memory_info();
}

/* ------------------------------------------------------------------ */
/* roboplay_app_init                                                  */
/*                                                                    */
/* Initialize all parts needed for the RoboPlay application           */
/* ------------------------------------------------------------------ */
void roboplay_app_init(void)
{
  // Initialize the players host
  player_host_init();

  // Initialize the text-ui dialog system
  dialog_init();

  dialog_draw_main();
  roboplay_app_draw_memory_info();
  dialog_draw_device_status(&g_msx_devices_availability);
  dialog_draw_file_list();
}

/* ------------------------------------------------------------------ */
/* flush_key_buffer                                                   */
/*                                                                    */
/* Empty the BIOS keyboard buffer (same effect as KILBUF).            */
/* ------------------------------------------------------------------ */
static void flush_key_buffer(void)
{
  __asm
    di
    ld  hl,(0xF3FA)     ; GETPNT
    ld  (0xF3F8),hl     ; PUTPNT = GETPNT -> buffer empty
  __endasm;
}

static void roboplay_app_add_vis_group(vis_group_t *layout, uint8_t *count,
                                       uint8_t first, uint8_t channels,
                                       uint8_t style, const char *label)
{
  layout[*count].first = first;
  layout[*count].count = channels;
  layout[*count].style = style;
  layout[*count].label = label;
  (*count)++;
}

static uint8_t roboplay_app_build_vis_layout(vis_group_t *layout)
{
  const uint16_t declared_types = g_audio_selection.declared_types;
  uint8_t count = 0;

  if (g_audio_selection.opl_backend != OPL_BACKEND_NONE &&
      (declared_types & (AUDIO_TYPE_BIT(AUDIO_TYPE_OPL1) |
                         AUDIO_TYPE_BIT(AUDIO_TYPE_OPL2) |
                         AUDIO_TYPE_BIT(AUDIO_TYPE_OPL2_DUAL) |
                         AUDIO_TYPE_BIT(AUDIO_TYPE_OPL3) |
                         AUDIO_TYPE_BIT(AUDIO_TYPE_OPL4_FM))))
  {
    const char *label = "OPL";
    uint8_t channels = (declared_types & (AUDIO_TYPE_BIT(AUDIO_TYPE_OPL2_DUAL) |
                                          AUDIO_TYPE_BIT(AUDIO_TYPE_OPL3) |
                                          AUDIO_TYPE_BIT(AUDIO_TYPE_OPL4_FM))) ? 18 : 9;

    if (declared_types & AUDIO_TYPE_BIT(AUDIO_TYPE_OPL2_DUAL))
      label = "2xOPL2";
    else if (declared_types & AUDIO_TYPE_BIT(AUDIO_TYPE_OPL3))
      label = "OPL3";
    else if (declared_types & AUDIO_TYPE_BIT(AUDIO_TYPE_OPL4_FM))
      label = "OPL4 FM";
    else if (declared_types & AUDIO_TYPE_BIT(AUDIO_TYPE_OPL2))
      label = "OPL2";
    else if (declared_types & AUDIO_TYPE_BIT(AUDIO_TYPE_OPL1))
      label = "OPL1";

    roboplay_app_add_vis_group(layout, &count, VIS_OPL_BASE, channels, VIS_HOLLOW, label);
  }

  if (g_audio_selection.opll_backend != OPLL_BACKEND_NONE &&
      (declared_types & AUDIO_TYPE_BIT(AUDIO_TYPE_OPLL)))
    roboplay_app_add_vis_group(layout, &count, VIS_OPLL_BASE, 14, VIS_DITHER, "OPLL");

  if (g_audio_selection.opm_backend != OPM_BACKEND_NONE &&
      (declared_types & AUDIO_TYPE_BIT(AUDIO_TYPE_OPM)))
    roboplay_app_add_vis_group(layout, &count, VIS_OPM_BASE, 8, VIS_DITHER, "OPM");

  if (g_audio_selection.opl_backend == OPL_BACKEND_MOONSOUND &&
      (declared_types & AUDIO_TYPE_BIT(AUDIO_TYPE_OPL4_WAVE)) )
    roboplay_app_add_vis_group(layout, &count, VIS_OPL4W_BASE, 24, VIS_SOLID, "OPL4 WAVE");

  if (g_audio_selection.psg_backend != PSG_BACKEND_NONE &&
      (declared_types & (AUDIO_TYPE_BIT(AUDIO_TYPE_PSG) |
                         AUDIO_TYPE_BIT(AUDIO_TYPE_PSG_DUAL))))
  {
    uint8_t channels = (declared_types & AUDIO_TYPE_BIT(AUDIO_TYPE_PSG_DUAL)) ? 6 : 3;
    roboplay_app_add_vis_group(layout, &count, VIS_PSG_BASE, channels, VIS_SOLID, "PSG");
  }

  if (g_audio_selection.scc_backend != SCC_BACKEND_NONE &&
      (declared_types & AUDIO_TYPE_BIT(AUDIO_TYPE_SCC)))
    roboplay_app_add_vis_group(layout, &count, VIS_SCC_BASE, 5, VIS_SOLID, "SCC");

  if (g_audio_selection.saa1099_backend != SAA1099_BACKEND_NONE &&
      (declared_types & AUDIO_TYPE_BIT(AUDIO_TYPE_SAA1099)))
    roboplay_app_add_vis_group(layout, &count, VIS_SAA_BASE, 6, VIS_SOLID, "SAA");

  if (g_audio_selection.sid_backend != SID_BACKEND_NONE &&
      (declared_types & AUDIO_TYPE_BIT(AUDIO_TYPE_SID)))
    roboplay_app_add_vis_group(layout, &count, VIS_SID_BASE, 3, VIS_SOLID, "SID");

  if (g_audio_selection.adpcm_backend == ADPCM_BACKEND_MSX_AUDIO &&
      (declared_types & AUDIO_TYPE_BIT(AUDIO_TYPE_ADPCM)))
    roboplay_app_add_vis_group(layout, &count, VIS_ADPCM_BASE, 1, VIS_SOLID, "ADPCM");

  return count;
}

/* ------------------------------------------------------------------ */
/* roboplay_app_play_selected_path                                    */
/* ------------------------------------------------------------------ */
static void roboplay_app_play_selected_path(const char *selected_path)
{
  static vis_group_t vis_layout[9];
  uint8_t vis_group_count;

  // Load the selected path into the player host
  player_host_load_player(selected_path);
  player_host_load_song(selected_path);

  // Update the player dialog to reflect the new song
  roboplay_app_show_player_info();

  vis_group_count = roboplay_app_build_vis_layout(vis_layout);
  if (vis_group_count)
    vis_init(vis_layout, vis_group_count, 3);

  // Start the timers to control playback timing
  timers_start();
  
  // Rewind to the first subsong before starting playback
  player_host_rewind(0);

  // Set initial refresh rate for the player.
  player_host_update_refresh_rate();

  // Keep playing until ESC; rewind whenever the player reports the song ended.
  while (true)
  {
    if(!player_host_update())
      player_host_rewind(0);

    if (vis_group_count)
      vis_tick();

    // Scan the keyboard
    kbd_scan(keys);

    // Exit playback if ESC is pressed
    if(KBD_DOWN(keys, MSXKEY_ESC)) break;

    // Wait for the next timer tick to occur
    while (!timers_next_tick_occurred());

    // Reset timers for the next tick
    timers_reset();
  }

  // Restore application code/data pages before removing the visualizer.
  page_mapping_restore_application_pages();
  vis_off();

  // Make sure the ESC that stopped playback can't leak into the dialog
  flush_key_buffer();

  // Stop timers and re-enable interrupts after playback ends
  timers_stop();
  dialog_clear_loading_status();
  dialog_clear_song_description();
}

/* ------------------------------------------------------------------ */
/* roboplay_app_main_loop                                             */
/*                                                                    */
/* Handle the main loop of the application                            */
/* ------------------------------------------------------------------ */
void roboplay_app_main_loop(void)
{
  // Enter the main application loop, which will handle user input and playback
  bool exit_requested = false;
  while (!exit_requested)
  {
    // Enter the dialog control loop
    dialog_control();

    // Use selected path from dialog if available
    if (g_dialog_selected_path && g_dialog_selected_path[0] != '\0')
    {
      // Play the selected path
      roboplay_app_play_selected_path(g_dialog_selected_path);

      // Restore default page 1 and page 2 segments after playback
      page_mapping_restore_application_pages();

      // Reset the player host after playback to ensure a clean state for the next selection
      player_host_reset();

      // Refresh file list after playback
      dialog_refresh_file_list();
      dialog_clear_player_info();
      dialog_reset_used_devices();

      // Redraw memory info after playback
      roboplay_app_draw_memory_info();
    }
    else
    {
      // No path selected, exit the application
      exit_requested = true;
    }
  }
}
