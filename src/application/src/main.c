/* 
 * RoboPlay main entry point.
 */

#include "roboplay_app.h"

/* ------------------------------------------------------------------ */
/* main                                                               */
/* ------------------------------------------------------------------ */
int main(char **argv, int argc)
{
  argv;
  argc;

  // Initialize the application and set up the abort exit routine.
  roboplay_app_init();

  // Enter the main application loop, which will handle user input and playback.
  roboplay_app_main_loop();

  // Return to DOS
  return 0;
}