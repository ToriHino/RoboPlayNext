/* dialog.h - Header file for dialog related functions
 *
 * This file defines the interface for managing and rendering the dialog
 * of the RoboPlay application. It includes function declarations for initializing
 * the dialog system, drawing the main dialog, and displaying the current path.
 */

#ifndef __DIALOG_H
#define __DIALOG_H

#include <stdbool.h>
#include <stdint.h>

#include "msx_devices_availability.h"
#include "player_host_audio_types.h"

#define DIALOG_SELECTED_PATH_SIZE 128

/* Key codes understood by dialog_process_key(). These are the BIOS/DOS
 * character codes, so the keys can come from the BIOS keyboard buffer
 * (idle) or be synthesized from the keyboard matrix (while playing). */
#define DIALOG_KEY_UP        30
#define DIALOG_KEY_DOWN      31
#define DIALOG_KEY_RIGHT     28
#define DIALOG_KEY_LEFT      29
#define DIALOG_KEY_ENTER     13
#define DIALOG_KEY_HOME      11
#define DIALOG_KEY_BACKSPACE 8

/* Result of a single, non-blocking dialog step */
typedef enum
{
  DIALOG_RESULT_NONE = 0,      /* Nothing special happened                       */
  DIALOG_RESULT_FILE_SELECTED, /* g_dialog_selected_path holds the chosen file   */
  DIALOG_RESULT_QUIT           /* User asked to leave the application            */
} DIALOG_RESULT;

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
void          dialog_init(void);
void          dialog_restore_start_location(void);
void          dialog_draw_main(void);
void          dialog_draw_file_list(void);
void          dialog_refresh_file_list(void);
DIALOG_RESULT dialog_poll(void);
DIALOG_RESULT dialog_process_key(int key);
bool          dialog_select_next_file(void);
void          dialog_draw_device_status(const MSX_DEVICES_AVAILABILITY *const availability);

void dialog_draw_memory_info(uint16_t total_ram_in_kb, uint16_t used_ram_in_kb);
void dialog_clear_player_info(void);
void dialog_draw_player_info(const char *player, const char *title, const char *author);
void dialog_draw_song_description(const char *description);
void dialog_start_loading_status(const char *prefix, const char *filename);
void dialog_finish_loading_status(bool success);
void dialog_clear_loading_status(void);
void dialog_clear_song_description(void);
void dialog_show_message(const char *message);
void dialog_show_used_devices(const PLAYER_HOST_AUDIO_SELECTION *const selection);
void dialog_reset_used_devices(void);

#endif /* __DIALOG_H */