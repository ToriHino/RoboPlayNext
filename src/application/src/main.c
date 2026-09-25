/* 
 * RoboPlay main entry point.
 */

#include "vdp_text80.h"
#include "dos2_mapper.h"
#include "dos2_functions.h"

#include "roboplay_app.h"

static dos2_mapper_handle_t g_original_P1;
static dos2_mapper_handle_t g_original_P2;

void app_bootstrap_abort_exit(void);

/* ------------------------------------------------------------------ */
/* main                                                               */
/* ------------------------------------------------------------------ */
int main(char **argv, int argc)
{
  argv;
  argc;
  
  // Initialize MSX-DOS2 mapper support
  if(!dos2_mapper_init()) dos2_terminate(_IBDOS); 

  // Store current P1 and P2 memory segments
  g_original_P1 = dos2_mapper_get_p1();
  g_original_P2 = dos2_mapper_get_p2();

    // Initialize the application and set up the abort exit routine.
  dos2_define_abort_exit_routine(app_bootstrap_abort_exit);

  // Initialize the RoboPlay application
  roboplay_app_init();

  // Enter the main application loop
  roboplay_app_main_loop();

  // Return to DOS
  return 0;
}

/* ------------------------------------------------------------------ */
/* app_bootstrap_abort_exit                                           */
/*                                                                    */
/* Aborts and exits the application, performing necessary cleanup.    */
/* ------------------------------------------------------------------ */
void app_bootstrap_abort_exit(void)
{
  // Clear the screen before exiting
  vdp_cls();

  // Restore original P1 and P2 memory segments
  dos2_mapper_put_p1(g_original_P1);
  dos2_mapper_put_p2(g_original_P2);

  // Shutdown MSX-DOS2 mapper support
  dos2_mapper_shutdown();
}
