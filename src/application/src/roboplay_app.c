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

#include "roboplay_app.h"
#include "roboplay_app_internal.h"

static uint8_t keys[KBD_NUM_ROWS];

/* Visualizer state for the song that is playing */
vis_group_t g_vis_layout[9];
uint8_t     g_vis_group_count;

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
/* roboplay_app_play_loop                                             */
/*                                                                    */
/* Handle the play loop of a song                                     */
/* ',' and '.' select the previous / next subsong                     */
/* ------------------------------------------------------------------ */
static bool roboplay_app_play_loop(void)
{
  uint8_t       subsong       = 0;
  const uint8_t subsongs      = player_host_get_subsongs();
  bool          prev_was_down = false;
  bool          next_was_down = false;

  // Keep playing until ESC or SPACE; rewind whenever the player reports the song ended.
  while (true)
  {
    // Loop the current subsong if finished
    if (!player_host_update()) player_host_rewind(subsong);

    // Handle the visualizer
    if (g_vis_group_count) vis_tick();

    // Scan the keyboard
    kbd_scan(keys);

    // Exit playback if ESC is pressed
    if (KBD_DOWN(keys, MSXKEY_ESC)) return false;
    if (KBD_DOWN(keys, MSXKEY_SPACE)) return true;

    // Step through the subsongs, once per key press, wrapping at both ends
    if (subsongs > 1)
    {
      const bool prev_down = KBD_DOWN(keys, MSXKEY_INTL_COMMA);
      const bool next_down = KBD_DOWN(keys, MSXKEY_INTL_PERIOD);

      if (prev_down && !prev_was_down)
      {
        subsong = subsong ? subsong - 1 : subsongs - 1;
        player_host_rewind(subsong);
        roboplay_app_draw_song_description();
      }
      else if (next_down && !next_was_down)
      {
        subsong = (subsong + 1 < subsongs) ? subsong + 1 : 0;
        player_host_rewind(subsong);
        roboplay_app_draw_song_description();
      }

      prev_was_down = prev_down;
      next_was_down = next_down;
    }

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