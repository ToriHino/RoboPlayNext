/* 
 * RoboPlay application
 */

#include "dos2_functions.h"
#include "dos2_mapper.h"
#include "vdp_text80.h"

#include "dialog.h"

dos2_mapper_handle_t g_original_P1;
dos2_mapper_handle_t g_original_P2;

/* ------------------------------------------------------------------ */
/* app_bootstrap_abort_exit                                           */
/*                                                                    */
/* Aborts and exits the application, performing necessary cleanup.    */
/* ------------------------------------------------------------------ */
static void app_bootstrap_abort_exit(void)
{
  // Clear the screen before exiting
  vdp_cls();

  // Shutdown MSX-DOS2 mapper support
  dos2_mapper_put_p1(g_original_P1);
  dos2_mapper_put_p2(g_original_P2);
  dos2_mapper_shutdown();
}

/* ------------------------------------------------------------------ */
/* roboplay_app_init                                                  */
/*                                                                    */
/* Initialize all parts needed for the RoboPlay application           */
/* ------------------------------------------------------------------ */
void roboplay_app_init(void)
{
  // Initialize MSX-DOS2 mapper support
  dos2_mapper_init();
  g_original_P1 = dos2_mapper_get_p1();
  g_original_P2 = dos2_mapper_get_p2();

  // Initialize the application and set up the abort exit routine.
  dos2_define_abort_exit_routine(app_bootstrap_abort_exit);

  // Initialize the players host, which will handle the audio playback.
//  player_host_init();

  // Initialize the the text-ui dialog system.
  dialog_init();
}

/* ------------------------------------------------------------------ */
/* roboplay_app_main_loop                                             */
/*                                                                    */
/* Handle the main loop of the application                            */
/* ------------------------------------------------------------------ */
void roboplay_app_main_loop(void)
{
  // dialog_draw_main();
  // dialog_draw_memory_info(player_host_total_segment_count() * 16, 0);
  // dialog_draw_device_status(&g_msx_devices_availability);
  // dialog_draw_file_list();
}