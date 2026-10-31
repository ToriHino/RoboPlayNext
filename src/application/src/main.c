/* 
 * RoboPlay main entry point.
 */

#include "dos2_functions.h"
#include "page_mapping.h"
#include "vdp_text80.h"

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

  // Initialize the application and set up the abort exit routine.
  dos2_define_abort_exit_routine(app_bootstrap_abort_exit);

  // Initialize the RoboPlay application
  roboplay_app_init();

  // Enter the main application loop
  roboplay_app_main_loop();

  // Return to DOS
  return 0;
}
