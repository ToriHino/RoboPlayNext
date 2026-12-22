/*
 * RoboPlay application
 */

#include "dos2_mapper.h"

#include "keyboard.h"

#include "dialog.h"
#include "vis_layout.h"
#include "timers.h"
#include "player_host.h"
#include "config.h"

#define PLAYER_DIALOG_TEXT_SIZE        70
#define PLAYER_DIALOG_DESCRIPTION_SIZE 128

static uint8_t keys[KBD_NUM_ROWS];

// Resident buffer for the dialog-selected path
char g_dialog_selected_path[DIALOG_SELECTED_PATH_SIZE];

/* Visualizer state for the song that is playing */
static vis_group_t g_vis_layout[9];
static uint8_t     g_vis_group_count;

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
/* roboplay_app_dialog_text                                           */
/*                                                                    */
/* Clip a string returned by player_host to the dialog field width.   */
/* ------------------------------------------------------------------ */
static char *roboplay_app_dialog_text(char *text, uint8_t size)
{
  uint8_t n = 0;

  if (!text) return "";

  while (n < size - 1 && text[n])
    n++;
  text[n] = '\0';
  return text;
}

/* ------------------------------------------------------------------ */
/* roboplay_app_show_player_info                                      */
/*                                                                    */
/* Display player information in the dialog                           */
/* ------------------------------------------------------------------ */
static void roboplay_app_show_player_info(void)
{
  const char *player =
      roboplay_app_dialog_text(player_host_get_player_info(), PLAYER_DIALOG_TEXT_SIZE);
  const char *title =
      roboplay_app_dialog_text(player_host_get_song_title(), PLAYER_DIALOG_TEXT_SIZE);
  const char *author =
      roboplay_app_dialog_text(player_host_get_song_author(), PLAYER_DIALOG_TEXT_SIZE);
  const char *description =
      roboplay_app_dialog_text(player_host_get_song_description(), PLAYER_DIALOG_DESCRIPTION_SIZE);

  // Draw the player information in the dialog
  dialog_draw_player_info(player, title, author);
  dialog_draw_song_description(description);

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
  // Initialize dialog path
  g_dialog_selected_path[0] = '\0';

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
  // clang-format off
  __asm
    di
    ld  hl,(0xF3FA)     ; GETPNT
    ld  (0xF3F8),hl     ; PUTPNT = GETPNT -> buffer empty
  __endasm;
  // clang-format on
}

/* ------------------------------------------------------------------ */
/* roboplay_app_start_playback                                        */
/*                                                                    */
/* Load the selected path and start playing it.                       */
/* ------------------------------------------------------------------ */
static bool roboplay_app_start_playback(void)
{
  dialog_clear_loading_status();

  // Load the selected path into the player host
  if (!player_host_load_player(g_dialog_selected_path)) return false;
  if (!player_host_load_song(g_dialog_selected_path)) return false;

  // Update the player dialog to reflect the new song
  roboplay_app_show_player_info();

  g_vis_group_count = 0;
  if (!g_config.disable_visualizer)
  {
    g_vis_group_count = vis_build_layout(g_vis_layout);
    if (g_vis_group_count) vis_init(g_vis_layout, g_vis_group_count, 3);
  }

  // Start the timers to control playback timing
  timers_start();

  // Rewind to the first subsong before starting playback
  player_host_rewind(0);

  // Set initial refresh rate for the player.
  player_host_init_refresh_rate();

  return true;
}

static bool roboplay_app_start_next_playback(void)
{
  while (dialog_select_next_file())
  {
    if (roboplay_app_start_playback()) return true;

    player_host_reset();
  }

  dialog_clear_loading_status();
  return false;
}

/* ------------------------------------------------------------------ */
/* roboplay_app_stop_playback                                         */
/*                                                                    */
/* Stop the current song and bring the dialog back to its idle state. */
/* ------------------------------------------------------------------ */
static void roboplay_app_stop_playback(void)
{
  // Remove the visualizer
  if (!g_config.disable_visualizer && g_vis_group_count) vis_off();

  // Make sure the ESC that stopped playback can't leak into the dialog
  flush_key_buffer();

  // Stop timers and re-enable interrupts after playback ends
  timers_stop();
  dialog_clear_loading_status();
  dialog_clear_song_description();
}

/* ------------------------------------------------------------------ */
/* roboplay_app_play_loop                                             */
/*                                                                    */
/* Handle the play loop of a song                                     */
/* ------------------------------------------------------------------ */
static bool roboplay_app_play_loop(void)
{
  // Keep playing until ESC or SPACE; rewind whenever the player reports the song ended.
  while (true)
  {
    // Loop the player if finished
    if (!player_host_update()) player_host_rewind(0);

    // Handle the visualizer
    if (g_vis_group_count) vis_tick();

    // Scan the keyboard
    kbd_scan(keys);

    // Exit playback if ESC is pressed
    if (KBD_DOWN(keys, MSXKEY_ESC)) return false;
    if (KBD_DOWN(keys, MSXKEY_SPACE)) return true;

    // Wait for the next timer tick to occur
    while (!timers_next_tick_occurred())
      ;

    // Reset timers for the next tick
    timers_reset();
  }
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
    DIALOG_RESULT result = dialog_poll();

    if (result == DIALOG_RESULT_QUIT)
    {
      exit_requested = true;
    }
    else if (result == DIALOG_RESULT_FILE_SELECTED)
    {
      // Play the selected path
      if (roboplay_app_start_playback())
      {
        while (true)
        {
          bool play_next = roboplay_app_play_loop();
          roboplay_app_stop_playback();

          // Reset the player host after playback to ensure a clean state for the next
          // selection
          player_host_reset();

          // Clean up the dialog after playback ends
          dialog_clear_player_info();
          dialog_reset_used_devices();

          if (!play_next || !roboplay_app_start_next_playback()) break;
        }

        // Redraw memory info after playback
        roboplay_app_draw_memory_info();
      }
    }
  }
}
