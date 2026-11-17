/* 
 * RoboPlay application
 */

#include "dos2_mapper.h"

#include "keyboard.h"

#include "dialog.h"
#include "vis_layout.h"
#include "timers.h"
#include "player_host.h"

#define PLAYER_DIALOG_TEXT_SIZE 70
#define PLAYER_DIALOG_DESCRIPTION_SIZE 128

static uint8_t keys[KBD_NUM_ROWS];

// Resident buffer for the dialog-selected path
char g_dialog_selected_path[DIALOG_SELECTED_PATH_SIZE] = { 0 };

/* Visualizer state for the song that is playing */
static vis_group_t g_vis_layout[9];
static uint8_t g_vis_group_count;
 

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

/* ------------------------------------------------------------------ */
/* roboplay_app_start_playback                                        */
/*                                                                    */
/* Load the selected path and start playing it.                       */
/* ------------------------------------------------------------------ */
static bool roboplay_app_start_playback(void)
{
  dialog_clear_loading_status();

  // Load the selected path into the player host
  if(!player_host_load_player(g_dialog_selected_path)) return false;
  if(!player_host_load_song(g_dialog_selected_path)) return false;

  // Update the player dialog to reflect the new song
  roboplay_app_show_player_info();

  g_vis_group_count = vis_build_layout(g_vis_layout);
  if (g_vis_group_count)
    vis_init(g_vis_layout, g_vis_group_count, 3);

  // Start the timers to control playback timing
  timers_start();
  
  // Rewind to the first subsong before starting playback
  player_host_rewind(0);

  // Set initial refresh rate for the player.
  player_host_init_refresh_rate();

  return true;
}

/* ------------------------------------------------------------------ */
/* roboplay_app_stop_playback                                         */
/*                                                                    */
/* Stop the current song and bring the dialog back to its idle state. */
/* ------------------------------------------------------------------ */
static void roboplay_app_stop_playback(void)
{
  // Remove the visualizer
  vis_off();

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
static void roboplay_app_play_loop(void)
{
  // Keep playing until ESC; rewind whenever the player reports the song ended.
  while (true)
  {
    // Loop the player if finished
    if(!player_host_update())
      player_host_rewind(0);

    // Handle the visualizer
    if (g_vis_group_count) 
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

    if(result == DIALOG_RESULT_QUIT)
    {
      exit_requested = true;
    }
    else if(result == DIALOG_RESULT_FILE_SELECTED)
    {
      // Play the selected path
      if(roboplay_app_start_playback())
      {
        roboplay_app_play_loop();
        roboplay_app_stop_playback();

        // Reset the player host after playback to ensure a clean state for the next selection
        player_host_reset();

        // Refresh file list after playback
        dialog_clear_player_info();
        dialog_reset_used_devices();

        // Redraw memory info after playback
        roboplay_app_draw_memory_info();
      }
    }
  }
}
