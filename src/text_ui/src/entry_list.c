/* entry_list.c - Implementation file for entry list related functions
 *
 * This file contains the implementation for managing and displaying the entry list
 * in the RoboPlay application. It includes functions for building the entry list,
 * drawing it on the screen, and handling user interactions such as highlighting entries.
 * The entry list consists of drives, directories, and files, which are
 * displayed in a sorted manner.
 *
 */

#pragma codeseg CODE_PAGE_1

#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#include "dos2_functions.h"
#include "vdp_text80.h"
#include "config.h"

#include "entry_list.h"

#define LIST_X_POSITION 1
#define NAME_LENGTH     13
#define ROW_LENGTH      18
#define ROW_TEXT_LENGTH 18

#define MAX_DRIVES 8
#define MAX_DIRS   99
#define MAX_FILES  148
#define MAX_ROWS   18 /* rows 1..18 on screen */

/* ------------------------------------------------------------------ */
/* ENTRY structure                                                    */
/* ------------------------------------------------------------------ */
typedef struct
{
  char              row_text[ROW_TEXT_LENGTH + 1]; /* 19 chars + NULL */
  FOLDER_ENTRY_TYPE type;                          /*  1 byte         */
} ENTRY;                                           /* 20 bytes        */

/* ------------------------------------------------------------------ */
/* Global state                                                       */
/* ------------------------------------------------------------------ */
/* The entry arrays live in the entry-list segment, which is mapped on
 * page 2 (0x8000-0xBFFF) while the dialog works. Everything the
 * application keeps in its OWN page-2 memory (BSS that overflows past
 * 0x8000) is hidden behind this segment while it is mapped, and anything
 * the DOS calls write there lands in the segment instead. The base is the
 * original 0x8000; if the map file shows application data in that range,
 * move it up (the compile-time check below keeps the arrays inside page 2).
 *
 * The positions are derived from sizeof(ENTRY), so they stay correct
 * whatever size the compiler gives the enum member. */
#define ENTRY_ARRAYS_BASE 0x8000u

static ENTRY *const g_drives = (ENTRY *) (ENTRY_ARRAYS_BASE);
static ENTRY *const g_dirs   = (ENTRY *) (ENTRY_ARRAYS_BASE + (MAX_DRIVES) * sizeof(ENTRY));
static ENTRY *const g_files =
    (ENTRY *) (ENTRY_ARRAYS_BASE + (MAX_DRIVES + MAX_DIRS) * sizeof(ENTRY));

/* Fails to compile (negative array size) if the arrays do not fit in page 2 */
typedef char entry_arrays_fit_check
    [(ENTRY_ARRAYS_BASE + (MAX_DRIVES + MAX_DIRS + MAX_FILES) * sizeof(ENTRY) <= 0xC000u) ? 1 : -1];
typedef char entry_count_fits_check[(MAX_DRIVES + MAX_DIRS + MAX_FILES <= 255) ? 1 : -1];

static uint8_t g_drive_count;
static uint8_t g_dir_count;
static uint8_t g_file_count;

static ENTRY  *g_visible_entries[MAX_ROWS];
static uint8_t g_visible_count;
static uint8_t g_first_visible_index;

static const char g_empty_row[ROW_TEXT_LENGTH + 1] = "          ";

static uint8_t g_selected_row = 1;

/* ------------------------------------------------------------------ */
/* Entry list building functions                                      */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* format_name                                                        */
/*                                                                    */
/* Drives/dirs: space-pad to NAME_LENGTH-1, NUL terminate.            */
/* Files:     reformat to "AAAAAAAA.EEE", space-filled.               */
/* ------------------------------------------------------------------ */
static void format_name(char *name, FOLDER_ENTRY_TYPE type)
{
  if (type == FOLDER_ENTRY_TYPE_FILE)
  {
    char *dot = NULL;
    for (char *p = name; *p; p++)
    {
      if (*p == '.')
      {
        dot = p;
        break;
      }
    }

    if (dot == NULL)
    {
      uint8_t len = strlen(name);
      while (len < NAME_LENGTH - 1)
        name[len++] = ' ';
      name[NAME_LENGTH - 1] = '\0';
    }
    else
    {
      char buf[NAME_LENGTH];
      memset(buf, ' ', sizeof(buf));

      uint8_t base_len = (uint8_t) (dot - name);
      if (base_len > 8) base_len = 8;
      memcpy(buf, name, base_len);

      buf[8] = '.';

      const char *ext     = dot + 1;
      uint8_t     ext_len = strlen(ext);
      if (ext_len > 3) ext_len = 3;
      memcpy(&buf[9], ext, ext_len);

      buf[12] = '\0';
      memcpy(name, buf, NAME_LENGTH);
    }
  }
  else
  {
    uint8_t len = strlen(name);
    while (len < NAME_LENGTH - 1)
      name[len++] = ' ';
    name[NAME_LENGTH - 1] = '\0';
  }
}

/* ------------------------------------------------------------------ */
/* insert_sorted_array                                                */
/*                                                                    */
/* The new entry is already written at arr[*count] by the caller .    */
/* Shift entries up until the correct sorted position is found,       */
/* then place the new entry there and increment the count.            */
/* ------------------------------------------------------------------ */
static void insert_sorted_array(ENTRY *arr, uint8_t *count, const ENTRY *new_entry)
{
  /* Copy new entry locally so shifting cannot overwrite it */
  ENTRY tmp = *new_entry;

  uint8_t i = *count;

  while (i > 0 && strncmp(arr[i - 1].row_text, tmp.row_text, NAME_LENGTH - 1) > 0)
  {
    arr[i] = arr[i - 1];
    i--;
  }

  arr[i] = tmp;
  (*count)++;
}

/* ------------------------------------------------------------------ */
/* draw_entry_row                                                     */
/*                                                                    */
/* Renders a single table row for the given entry into screen VRAM.   */
/* ------------------------------------------------------------------ */
static void draw_entry_row(const ENTRY *e, uint8_t row)
{
  VDP_PRINT_AT(LIST_X_POSITION, row, ROW_TEXT_LENGTH, e->row_text);
}

/* ------------------------------------------------------------------ */
/* format_file_size                                                   */
/*                                                                    */
/* Writes 5 chars: 4 digits (space-padded) + suffix B/K/M.            */
/* Uses a decimal point when frac != 0 and whole < 100.               */
/* ------------------------------------------------------------------ */
static void format_file_size(char *buf, uint32_t size)
{
  char     suffix;
  uint32_t whole;
  uint8_t  frac;

  if (size < 1024UL)
  {
    whole  = size;
    frac   = 0;
    suffix = 'B';
  }
  else if (size < 1024UL * 1024UL)
  {
    whole  = size / 1024UL;
    frac   = (uint8_t) ((size % 1024UL) * 10 / 1024UL);
    suffix = 'K';
  }
  else
  {
    whole  = size / (1024UL * 1024UL);
    frac   = (uint8_t) ((size % (1024UL * 1024UL)) * 10 / (1024UL * 1024UL));
    suffix = 'M';
  }

  bool use_dot = (frac != 0 && whole < 100);

  if (use_dot)
  {
    if (whole < 10)
    {
      buf[0] = ' ';
      buf[1] = '0' + (uint8_t) whole;
      buf[2] = '.';
      buf[3] = '0' + frac;
    }
    else
    {
      buf[0] = '0' + (uint8_t) (whole / 10);
      buf[1] = '0' + (uint8_t) (whole % 10);
      buf[2] = '.';
      buf[3] = '0' + frac;
    }
  }
  else
  {
    buf[3] = '0' + (uint8_t) (whole % 10);
    whole /= 10;
    buf[2] = whole > 0 ? '0' + (uint8_t) (whole % 10) : ' ';
    whole /= 10;
    buf[1] = whole > 0 ? '0' + (uint8_t) (whole % 10) : ' ';
    whole /= 10;
    buf[0] = whole > 0 ? '0' + (uint8_t) (whole % 10) : ' ';
  }

  buf[4] = suffix;
  buf[5] = '\0';
}

/* ------------------------------------------------------------------ */
/* entry_list_build                                                   */
/*                                                                    */
/* Builds sorted drive, directory, and file entry tables from the     */
/* current DOS directory listing.                                     */
/* ------------------------------------------------------------------ */
void entry_list_build(void)
{
  g_drive_count = 0;
  g_dir_count   = 0;
  g_file_count  = 0;

  /* ------------------------------------------------------------------
   * 1. Drives — naturally A→H order, no sort needed
   * ------------------------------------------------------------------ */

  uint16_t drives = dos2_get_login_vector();

  for (uint8_t bit = 0; bit < 8; bit++)
  {
    if (!(drives & (1u << bit))) continue;

    if (g_drive_count >= MAX_DRIVES) break;

    ENTRY *e = &g_drives[g_drive_count++];
    char   name_buf[NAME_LENGTH];
    name_buf[0] = 'A' + bit;
    name_buf[1] = ':';
    name_buf[2] = '\0';
    e->type     = FOLDER_ENTRY_TYPE_DRIVE;
    format_name(name_buf, FOLDER_ENTRY_TYPE_DRIVE);
    memcpy(e->row_text, name_buf, NAME_LENGTH - 1);
    e->row_text[NAME_LENGTH - 1] = ' ';
    memcpy(&e->row_text[NAME_LENGTH], "[DRV]", 5);
    e->row_text[ROW_TEXT_LENGTH] = '\0';
  }

  /* ------------------------------------------------------------------
   * 2. Scan directory — insert dirs and files sorted
   * ------------------------------------------------------------------ */

  uint8_t errb  = dos2_find_first(ATTR_DIRECTORY, "*.*");
  uint8_t count = 0;
  while (!errb)
  {
    uint8_t     attr   = g_file_info_block.attribs;
    bool        is_dir = (attr & ATTR_DIRECTORY) != 0;
    const char *name   = g_file_info_block.filename;

    /* Skip . (self) but keep .. (parent) */
    if (is_dir && name[0] == '.' && name[1] == '\0')
    {
      errb = dos2_find_next();
      continue;
    }

    if (!is_dir && g_config.hide_known_extension)
    {
      const char *extension = strrchr(name, '.');
      if (extension && config_is_known_extension(extension + 1))
      {
        errb = dos2_find_next();
        continue;
      }
    }

    if (is_dir)
    {
      if (g_dir_count >= MAX_DIRS)
      {
        errb = dos2_find_next();
        continue;
      }

      /* Write candidate into the next free slot, then sort it in */
      ENTRY *e = &g_dirs[g_dir_count];
      char   name_buf[NAME_LENGTH];
      strncpy(name_buf, name, NAME_LENGTH - 1);
      name_buf[NAME_LENGTH - 1] = '\0';
      e->type                   = FOLDER_ENTRY_TYPE_DIRECTORY;
      format_name(name_buf, e->type);
      memcpy(e->row_text, name_buf, NAME_LENGTH - 1);
      e->row_text[NAME_LENGTH - 1] = ' ';
      memcpy(&e->row_text[NAME_LENGTH], "<DIR>", 5);
      e->row_text[ROW_TEXT_LENGTH] = '\0';
      insert_sorted_array(g_dirs, &g_dir_count, e);
    }
    else
    {
      if (g_file_count >= MAX_FILES)
      {
        errb = dos2_find_next();
        continue;
      }

      ENTRY   *e        = &g_files[g_file_count];
      uint32_t filesize = g_file_info_block.filesize;
      char     size_text[6];
      char     name_buf[NAME_LENGTH];
      strncpy(name_buf, name, NAME_LENGTH - 1);
      name_buf[NAME_LENGTH - 1] = '\0';
      e->type                   = FOLDER_ENTRY_TYPE_FILE;
      format_name(name_buf, e->type);
      format_file_size(size_text, filesize);
      memcpy(e->row_text, name_buf, NAME_LENGTH - 1);
      e->row_text[NAME_LENGTH - 1] = ' ';
      memcpy(&e->row_text[NAME_LENGTH], size_text, 5);
      e->row_text[ROW_TEXT_LENGTH] = '\0';
      insert_sorted_array(g_files, &g_file_count, e);
    }

    errb = dos2_find_next();
  }
}

/* ------------------------------------------------------------------ */
/* Entry list drawing functions                                       */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* entry_list_draw                                                    */
/*                                                                    */
/* Renders all drive, directory, and file entries into the text UI.   */
/* The list starts from g_first_visible_index instead of always from  */
/* 0.                                 */
/* ------------------------------------------------------------------ */
void entry_list_draw(void)
{
  uint8_t row         = 1;
  uint8_t total_count = g_drive_count + g_dir_count + g_file_count;

  if (total_count == 0)
  {
    g_visible_count       = 0;
    g_first_visible_index = 0;
  }
  else if (g_first_visible_index >= total_count)
  {
    g_first_visible_index = total_count - 1;
  }

  g_visible_count = 0;

  uint8_t drive_start = 0;
  uint8_t dir_start   = 0;
  uint8_t file_start  = 0;
  uint8_t index       = g_first_visible_index;

  if (index < g_drive_count)
  {
    drive_start = index;
  }
  else
  {
    index -= g_drive_count;
    drive_start = g_drive_count;

    if (index < g_dir_count)
    {
      dir_start = index;
    }
    else
    {
      index -= g_dir_count;
      dir_start  = g_dir_count;
      file_start = index;
    }
  }

  for (uint8_t i = drive_start; i < g_drive_count && row <= MAX_ROWS; i++, row++)
  {
    draw_entry_row(&g_drives[i], row);
    g_visible_entries[g_visible_count++] = &g_drives[i];
  }

  for (uint8_t i = dir_start; i < g_dir_count && row <= MAX_ROWS; i++, row++)
  {
    draw_entry_row(&g_dirs[i], row);
    g_visible_entries[g_visible_count++] = &g_dirs[i];
  }

  for (uint8_t i = file_start; i < g_file_count && row <= MAX_ROWS; i++, row++)
  {
    draw_entry_row(&g_files[i], row);
    g_visible_entries[g_visible_count++] = &g_files[i];
  }

  /* Clear remaining rows */
  for (uint8_t i = row; i < MAX_ROWS + 1; i++)
  {
    VDP_PRINT_AT(LIST_X_POSITION, i, ROW_TEXT_LENGTH, g_empty_row);
  }
}

/* ------------------------------------------------------------------ */
/* entry_list_set_first_visible_index                                 */
/*                                                                    */
/* Sets the index of the first visible entry in the list. This is     */
/* used for pagination when the total number of entries exceeds the   */
/* maximum rows that can be displayed. If the provided index is out   */
/* of bounds,it is adjusted to fit within the valid range.            */
/* ------------------------------------------------------------------ */
void entry_list_set_first_visible_index(uint8_t index)
{
  uint8_t total_count = g_drive_count + g_dir_count + g_file_count;

  if (total_count == 0)
  {
    g_first_visible_index = 0;
    return;
  }

  if (index >= total_count) index = total_count - 1;

  g_first_visible_index = index;
}

/* ------------------------------------------------------------------ */
/* entry_list_scroll_page_down                                        */
/*                                                                    */
/* Scrolls the entry list down by one page (MAX_ROWS). If the end of  */
/* the list is reached, it adjusts to show the last page.             */
/* ------------------------------------------------------------------ */
void entry_list_scroll_page_down(void)
{
  uint8_t total_count = g_drive_count + g_dir_count + g_file_count;
  if (total_count <= MAX_ROWS) return;

  uint8_t next_index = g_first_visible_index + MAX_ROWS;
  if (next_index + MAX_ROWS > total_count)
  {
    next_index = total_count - MAX_ROWS;
  }

  g_first_visible_index = next_index;
}

/* ------------------------------------------------------------------ */
/* entry_list_scroll_page_up                                          */
/*                                                                    */
/* Scrolls the entry list up by one page (MAX_ROWS). If the beginning */
/* of the list is reached, it adjusts to show the first page.         */
/* ------------------------------------------------------------------ */
void entry_list_scroll_page_up(void)
{
  if (g_first_visible_index >= MAX_ROWS)
  {
    g_first_visible_index -= MAX_ROWS;
  }
  else
  {
    g_first_visible_index = 0;
  }
}

/* ------------------------------------------------------------------ */
/* entry_list_highlight_first                                         */
/*                                                                    */
/* Highlights the first entry in the list (if any) and sets the       */
/* selected row to it.                                                */
/* ------------------------------------------------------------------ */
void entry_list_highlight_first(void)
{
  VDP_FILL_ATTR_NORMAL(ROW_TEXT_LENGTH, LIST_X_POSITION + 80 * g_selected_row);
  g_selected_row = 1;
  VDP_FILL_ATTR_BLINK(ROW_TEXT_LENGTH, LIST_X_POSITION + 80 * g_selected_row);
}

/* ------------------------------------------------------------------ */
/* entry_list_highlight_last                                          */
/*                                                                    */
/* Highlights the last visible entry in the list.                     */
/* ------------------------------------------------------------------ */
void entry_list_highlight_last(void)
{
  if (g_visible_count == 0) return;

  VDP_FILL_ATTR_NORMAL(ROW_TEXT_LENGTH, LIST_X_POSITION + 80 * g_selected_row);
  g_selected_row = g_visible_count;
  VDP_FILL_ATTR_BLINK(ROW_TEXT_LENGTH, LIST_X_POSITION + 80 * g_selected_row);
}

/* ------------------------------------------------------------------ */
/* entry_list_highlight_next                                          */
/*                                                                    */
/* Highlights the next entry in the list, if any. Updates the         */
/* selected row accordingly.                                          */
/* ------------------------------------------------------------------ */
void entry_list_highlight_next(void)
{
  if (g_selected_row < g_visible_count)
  {
    VDP_FILL_ATTR_NORMAL(ROW_TEXT_LENGTH, LIST_X_POSITION + 80 * g_selected_row);
    g_selected_row++;
    VDP_FILL_ATTR_BLINK(ROW_TEXT_LENGTH, LIST_X_POSITION + 80 * g_selected_row);
  }
  else
  {
    /* If not yet at the bottom, move one row down. */
    if (g_first_visible_index + g_visible_count < g_drive_count + g_dir_count + g_file_count)
    {
      g_first_visible_index++;
      entry_list_set_first_visible_index(g_first_visible_index);
      entry_list_draw();
    }
  }
}

/* ------------------------------------------------------------------ */
/* entry_list_highlight_previous                                      */
/*                                                                    */
/* Highlights the previous entry in the list, if any. Updates the     */
/* selected row accordingly.                                          */
/* ------------------------------------------------------------------ */
void entry_list_highlight_previous(void)
{
  if (g_selected_row > 1)
  {
    VDP_FILL_ATTR_NORMAL(ROW_TEXT_LENGTH, LIST_X_POSITION + 80 * g_selected_row);
    g_selected_row--;
    VDP_FILL_ATTR_BLINK(ROW_TEXT_LENGTH, LIST_X_POSITION + 80 * g_selected_row);
  }
  else
  {
    /* If not yet at the top, move one row up. */
    if (g_first_visible_index > 0)
    {
      g_first_visible_index--;
      entry_list_set_first_visible_index(g_first_visible_index);
      entry_list_draw();
    }
  }
}

/* ------------------------------------------------------------------ */
/* entry_list_select_next_file                                        */
/*                                                                    */
/* Selects the next file in the list without wrapping at the end.     */
/* ------------------------------------------------------------------ */
bool entry_list_select_next_file(void)
{
  ENTRY  *selected;
  uint8_t file_index;

  if (g_visible_count == 0 || g_selected_row == 0 || g_selected_row > g_visible_count) return false;

  selected = g_visible_entries[g_selected_row - 1];
  if (selected->type != FOLDER_ENTRY_TYPE_FILE) return false;

  for (file_index = 0; file_index < g_file_count; file_index++)
  {
    if (&g_files[file_index] == selected) break;
  }

  if (file_index + 1 >= g_file_count) return false;

  {
    uint8_t next_index = g_drive_count + g_dir_count + file_index + 1;

    if (next_index >= g_first_visible_index && next_index < g_first_visible_index + g_visible_count)
    {
      VDP_FILL_ATTR_NORMAL(ROW_TEXT_LENGTH, LIST_X_POSITION + 80 * g_selected_row);
      g_selected_row = next_index - g_first_visible_index + 1;
      VDP_FILL_ATTR_BLINK(ROW_TEXT_LENGTH, LIST_X_POSITION + 80 * g_selected_row);
    }
    else
    {
      entry_list_set_first_visible_index(next_index);
      entry_list_draw();
      entry_list_highlight_first();
    }
  }

  return true;
}

/* ------------------------------------------------------------------ */
/* Entry list data functions                                          */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* entry_list_get_selected_type                                       */
/*                                                                    */
/* Returns the type of the currently selected entry                   */
/* (drive, directory or file).                                        */
/* ------------------------------------------------------------------ */
FOLDER_ENTRY_TYPE entry_list_get_selected_type(void)
{
  return g_visible_entries[g_selected_row - 1]->type;
}

/* ------------------------------------------------------------------ */
/* entry_list_get_selected_name                                       */
/*                                                                    */
/* Returns the name of the currently selected entry.                  */
/* ------------------------------------------------------------------ */
const char *entry_list_get_selected_name(void)
{
  static char  name_buf[NAME_LENGTH];
  const ENTRY *e = g_visible_entries[g_selected_row - 1];
  memcpy(name_buf, e->row_text, NAME_LENGTH - 1);
  name_buf[NAME_LENGTH - 1] = '\0';
  return name_buf;
}