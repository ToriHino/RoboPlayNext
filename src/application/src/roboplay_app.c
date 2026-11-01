/* 
 * RoboPlay application
 */

#include "dos2_mapper.h"

#include "keyboard.h"
#include "page_mapping.h"

#include "dialog.h"
#include "vis_core.h"
#include "timers.h"
#include "player_host.h"

#define PLAYER_DIALOG_TEXT_SIZE 70

static uint8_t keys[KBD_NUM_ROWS];

// Resident buffer for the dialog-selected path
char g_dialog_selected_path[DIALOG_SELECTED_PATH_SIZE] = { 0 };


typedef struct
{
  char player[PLAYER_DIALOG_TEXT_SIZE];
  char title[PLAYER_DIALOG_TEXT_SIZE];
  char author[PLAYER_DIALOG_TEXT_SIZE];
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
static void roboplay_app_copy_dialog_text(char *destination, const char *source)
{
  uint8_t copied = 0;

  if (source)
  {
    while (copied < PLAYER_DIALOG_TEXT_SIZE - 1 && source[copied])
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
  roboplay_app_copy_dialog_text(g_player_dialog_info.player, player_host_get_player_info());
  roboplay_app_copy_dialog_text(g_player_dialog_info.title, player_host_get_song_title());
  roboplay_app_copy_dialog_text(g_player_dialog_info.author, player_host_get_song_author());

  // Draw the player information in the dialog
  dialog_draw_player_info(g_player_dialog_info.player, g_player_dialog_info.title, g_player_dialog_info.author);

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

/* ------------------------------------------------------------------ */
/* roboplay_app_play_selected_path                                    */
/* ------------------------------------------------------------------ */
static void roboplay_app_play_selected_path(const char *selected_path)
{
  // Load the selected path into the player host
  player_host_load_player(selected_path);
  player_host_load_song(selected_path);

  // Update the player dialog to reflect the new song
  roboplay_app_show_player_info();


  static const vis_group_t zsm_layout[] = {
    { VIS_OPM_BASE,  8, VIS_DITHER, "OPM"},
    { VIS_OPL_BASE, 18, VIS_HOLLOW, "OPL" },
  };

  vis_init(zsm_layout, 2, 3);      /* bars on rows 5..9, labels on row 10 */



  // Start the timers to control playback timing
  timers_start();

  // Set initial refresh rate for the player.
  player_host_update_refresh_rate();
  
  // Rewind to the first subsong before starting playback
  player_host_rewind(0);
  
  // Keep playing until ESC; rewind whenever the player reports the song ended.
  while (true)
  {
    if(!player_host_update())
      player_host_rewind(0);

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

  // Remove visualizer
  vis_off();

  // Make sure the ESC that stopped playback can't leak into the dialog
  flush_key_buffer();

  // Stop timers and re-enable interrupts after playback ends
  timers_stop();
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
