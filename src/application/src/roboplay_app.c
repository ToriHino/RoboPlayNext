/* 
 * RoboPlay application
 */

#include <stdbool.h>

#include "dos2_functions.h"
#include "dos2_mapper.h"
#include "vdp_text80.h"

#include "dialog.h"
#include "timers.h"
#include "player_host.h"

#define KB_ROW_ESC   7
#define KB_BIT_ESC   0x04   /* bit 2 */

__sfr __at 0xA9 PPI_B;      /* Register B - column input */
__sfr __at 0xAA PPI_C;      /* Register C - row select (bits 0-3) */


/* ------------------------------------------------------------------ */
/* roboplay_app_init                                                  */
/*                                                                    */
/* Initialize all parts needed for the RoboPlay application           */
/* ------------------------------------------------------------------ */
void roboplay_app_init(void)
{
  // Initialize the players host
  player_host_init();

  // Initialize the the text-ui dialog system.
  dialog_init();
}

/* ------------------------------------------------------------------ */
/* esc_pressed                                                        */
/*                                                                    */
/* Checks if the ESC key is currently pressed on the keyboard.        */
/* This function reads the keyboard state and returns true if the ESC */
/* key is pressed, and false otherwise.                               */
/* ------------------------------------------------------------------ */

bool esc_pressed(void)
{
    unsigned char old_c, col;

    old_c = PPI_C;
    PPI_C = (old_c & 0xF0) | KB_ROW_ESC;

    /* settling delay */
    __asm
        nop
        nop
    __endasm;

    col = PPI_B;

    /* restore row select so we don't leave a click/LED bit disturbed
       if something else (BIOS on return, etc.) expects it */
    PPI_C = old_c;

    return (col & KB_BIT_ESC) == 0;   /* 0 = pressed */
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
    ei
  __endasm;
}

/* ------------------------------------------------------------------ */
/* roboplay_app_play_selected_path                                    */
/* ------------------------------------------------------------------ */
void roboplay_app_play_selected_path(const char *selected_path)
{
  /* Load the selected path into the player host and start playback. */
  player_host_load_player(selected_path);
  player_host_load_song(selected_path);

  /* Draw player info */
  dialog_draw_player_info(
    g_player_interface->get_player_info(), 
    g_player_interface->get_song_title(), 
    g_player_interface->get_song_author());

  /* Update memory info */
  dialog_draw_memory_info(player_host_total_segment_count() * 16, player_host_used_segment_count() * 16);
    
  /* Start timers and enter the playback loop, which will update the player interface. */
  timers_start();

  g_player_interface->rewind(0);
  while (g_player_interface->update())
  {
    /* Exit playback if ESC is pressed. */
    if(esc_pressed()) break;

    /* Wait for the next timer tick to occur. */
    while (!timers_next_tick_occurred());

    /* Reset timers for the next tick. */
    timers_reset();
  }

  /* Make sure the ESC that stopped playback can't leak into the dialog */
  flush_key_buffer();

  /* Stop timers and re-enable interrupts after playback ends. */
  timers_stop();

  /* Clear player info */
  dialog_clear_player_info();

  /* Clear used devices indications */
  dialog_reset_used_devices();

  /* Update memory info */
  dialog_draw_memory_info(player_host_total_segment_count() * 16, 0);
}

/* ------------------------------------------------------------------ */
/* roboplay_app_main_loop                                             */
/*                                                                    */
/* Handle the main loop of the application                            */
/* ------------------------------------------------------------------ */
void roboplay_app_main_loop(void)
{
  dialog_draw_main();
  dialog_draw_memory_info(dos2_mapper_get_total_segments() * 16, dos2_mapper_get_free_segments() * 16);
  dialog_draw_device_status(&g_msx_devices_availability);
  dialog_draw_file_list();

  /* Enter the main application loop, which will handle user input and playback. */
  bool exit_requested = false;
  while (!exit_requested)
  {
     /* Enter the dialog control loop/ */
     dialog_control();

    /* Use selected path from dialog if available */
    const char *selected_path = dialog_get_selected_path();
    if (selected_path && selected_path[0] != '\0')
    {
      /* Play the selected path. */
      roboplay_app_play_selected_path(selected_path);

      /* Reset the player host after playback to ensure a clean state for the next selection. */
      player_host_reset();

      /* Refressh file list after playback */
      dialog_refresh_file_list();  
    }
    else
    {
      /* No path selected, exit the application. */
      exit_requested = true;
    }
  }
}