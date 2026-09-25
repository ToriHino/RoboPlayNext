
/* dialog.h - Header file for dialog related functions
 *
 * This file defines the interface for managing and rendering the dialog
 * of the RoboPlay application. It includes function declarations for initializing
 * the dialog system, drawing the main dialog, and displaying the current path.
 */

#ifndef __DIALOG_H
#define __DIALOG_H

#include <stdint.h>

#include "msx_devices_availability.h"

/* ------------------------------------------------------------------ */
/* Forward declarations                                               */
/* ------------------------------------------------------------------ */
typedef struct PLAYER_HOST_AUDIO_SELECTION PLAYER_HOST_AUDIO_SELECTION;

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
void dialog_init(void);
void dialog_draw_main(void);
void dialog_draw_file_list(void);
void dialog_refresh_file_list(void);
void dialog_control(void);
void dialog_draw_device_status(const MSX_DEVICES_AVAILABILITY * const availability);

void dialog_draw_memory_info(uint16_t total_ram_in_kb, uint16_t used_ram_in_kb);
void dialog_clear_player_info(void);
void dialog_draw_player_info(const char *player, const char *title, const char *author);
void dialog_show_message(const char *format, ...);
void dialog_show_used_devices(const PLAYER_HOST_AUDIO_SELECTION * const selection);
void dialog_reset_used_devices(void);

/* 
 * Returns the full path of the file selected by `dialog_control()`.
 * The returned pointer is valid until the next call into the dialog overlay.
 */
const char *dialog_get_selected_path(void);

#endif /* __DIALOG_H */