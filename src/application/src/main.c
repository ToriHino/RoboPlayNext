/* 
 * RoboPlay main entry point.
 */

#include "dos2_functions.h"
#include "vdp_text80.h"

#include "page_mapping.h"
#include "config.h"

#include "dialog.h"
#include "roboplay_app.h"

/* ------------------------------------------------------------------ */
/* app_bootstrap_abort_exit                                           */
/*                                                                    */
/* Aborts and exits the application, performing necessary cleanup.    */
/* ------------------------------------------------------------------ */
void app_bootstrap_abort_exit(void)
{
  // Clear the screen before exiting
  vdp_cls();

  // Stop page mapping support
  page_mapping_deinit();

  // Restore the DOS location from before RoboPlay changed it
  dialog_restore_start_location();
 
}

/* ------------------------------------------------------------------ */
/* main                                                               */
/* ------------------------------------------------------------------ */
int main(char **argv, int argc)
{
  argv;
  argc;

  // Initialize page mapping support
  page_mapping_init();

  // Set up the abort and exit routine.
  dos2_define_abort_exit_routine(app_bootstrap_abort_exit);

  // Read configuration options
  if (!config_load())
    config_defaults();

  // Initialize the RoboPlay application
  roboplay_app_init();

  // Enter the main application loop
  roboplay_app_main_loop();

  dialog_restore_start_location();

  // Return to DOS
  return 0;
}
