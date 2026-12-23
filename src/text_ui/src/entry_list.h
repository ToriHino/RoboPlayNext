/* entry_list.h - Header file for entry list related functions
 *
 * This file defines the interface for managing and displaying the entry list
 * in the RoboPlay application. It includes function declarations for building
 * the entry list, drawing it on the screen, and handling user interactions
 * such as highlighting entries.
 * The entry list consists of drives, directories, and files, which are
 * displayed in a sorted manner.
 */

#ifndef __ENTRY_LIST_H
#define __ENTRY_LIST_H

#include <stdbool.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Entry type                                                         */
/* ------------------------------------------------------------------ */
typedef enum
{
  FOLDER_ENTRY_TYPE_DRIVE,
  FOLDER_ENTRY_TYPE_DIRECTORY,
  FOLDER_ENTRY_TYPE_FILE
} FOLDER_ENTRY_TYPE;

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
void entry_list_build(void);
void entry_list_draw(void);
void entry_list_set_first_visible_index(uint16_t index);
void entry_list_scroll_page_down(void);
void entry_list_scroll_page_up(void);

void entry_list_highlight_first(void);
void entry_list_highlight_last(void);
void entry_list_highlight_next(void);
void entry_list_highlight_previous(void);
bool entry_list_select_next_file(void);

FOLDER_ENTRY_TYPE entry_list_get_selected_type(void);
const char       *entry_list_get_selected_name(void);

#endif /* __ENTRY_LIST_H */