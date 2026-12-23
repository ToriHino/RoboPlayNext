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

#define MAX_DRIVES    8
#define WINDOW_SIZE   700 /* dirs + files held in memory at once */
#define WINDOW_MARGIN 100 /* entries kept around the screen after a reload */
#define MAX_ROWS      18  /* rows 1..18 on screen */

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
/* Directories and files form one list, sorted by type and then by name,
 * which can be longer than what fits in memory. Only a window of it is
 * loaded. g_order holds the store slots of the window in sorted order, so
 * sorting moves 2 bytes per entry instead of a whole ENTRY. */
#define ENTRY_ARRAYS_BASE 0x8000u

static ENTRY *const    g_drives = (ENTRY *) (ENTRY_ARRAYS_BASE);
static ENTRY *const    g_store  = (ENTRY *) (ENTRY_ARRAYS_BASE + MAX_DRIVES * sizeof(ENTRY));
static uint16_t *const g_order =
    (uint16_t *) (ENTRY_ARRAYS_BASE + (MAX_DRIVES + WINDOW_SIZE) * sizeof(ENTRY));

/* Fails to compile (negative array size) if the arrays do not fit in page 2 */
typedef char entry_arrays_fit_check
    [((MAX_DRIVES + WINDOW_SIZE) * sizeof(ENTRY) + WINDOW_SIZE * sizeof(uint16_t) <= 0x4000u) ? 1
                                                                                              : -1];

static uint8_t  g_drive_count;
static uint16_t g_item_count;   /* all dirs + files in the directory */
static uint16_t g_window_start; /* list position of the first loaded item */
static uint16_t g_window_count;

static ENTRY   *g_visible_entries[MAX_ROWS];
static uint8_t  g_visible_count;
static uint16_t g_first_visible_index;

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
/* compare_entries                                                    */
/*                                                                    */
/* Sort order: directories before files, then by name.                */
/* ------------------------------------------------------------------ */
static int compare_entries(const ENTRY *a, const ENTRY *b)
{
  if (a->type != b->type) return a->type == FOLDER_ENTRY_TYPE_DIRECTORY ? -1 : 1;
  return strncmp(a->row_text, b->row_text, NAME_LENGTH - 1);
}

/* ------------------------------------------------------------------ */
/* window_insert                                                      */
/*                                                                    */
/* Inserts an entry in the sorted window. When the window is full,    */
/* the last entry is dropped, or the first one with keep_last.        */
/* ------------------------------------------------------------------ */
static void window_insert(const ENTRY *e, bool keep_last)
{
  uint16_t low  = 0;
  uint16_t high = g_window_count;
  uint16_t slot;

  while (low < high)
  {
    uint16_t mid = (low + high) / 2;
    if (compare_entries(&g_store[g_order[mid]], e) < 0)
      low = mid + 1;
    else
      high = mid;
  }

  if (g_window_count < WINDOW_SIZE)
  {
    slot = g_window_count;
    memmove(&g_order[low + 1], &g_order[low], (g_window_count - low) * sizeof(uint16_t));
    g_window_count++;
  }
  else if (!keep_last)
  {
    if (low == WINDOW_SIZE) return;
    slot = g_order[WINDOW_SIZE - 1];
    memmove(&g_order[low + 1], &g_order[low], (WINDOW_SIZE - 1 - low) * sizeof(uint16_t));
  }
  else
  {
    if (low == 0) return;
    slot = g_order[0];
    low--;
    memmove(&g_order[0], &g_order[1], low * sizeof(uint16_t));
  }

  g_store[slot] = *e;
  g_order[low]  = slot;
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
/* load_window                                                        */
/*                                                                    */
/* Scans the current directory and loads one window of it:            */
/*   LOAD_FIRST  : the first entries of the list                      */
/*   LOAD_FROM   : the first entries starting at bound                */
/*   LOAD_AFTER  : the first entries after bound                      */
/*   LOAD_BEFORE : the last entries before bound                      */
/* Returns the number of dirs and files in the whole directory.       */
/* ------------------------------------------------------------------ */
typedef enum
{
  LOAD_FIRST,
  LOAD_FROM,
  LOAD_AFTER,
  LOAD_BEFORE
} LOAD_MODE;

static uint16_t load_window(LOAD_MODE mode, const ENTRY *bound)
{
  uint16_t total = 0;
  ENTRY    limit;
  ENTRY    e;

  /* Copy the bound, its store slot gets reused while loading */
  if (mode != LOAD_FIRST) limit = *bound;

  g_window_count = 0;

  uint8_t errb = dos2_find_first(ATTR_DIRECTORY, "*.*");
  for (; !errb; errb = dos2_find_next())
  {
    bool        is_dir = (g_file_info_block.attribs & ATTR_DIRECTORY) != 0;
    const char *name   = g_file_info_block.filename;

    /* Skip . (self) but keep .. (parent) */
    if (is_dir && name[0] == '.' && name[1] == '\0') continue;

    if (!is_dir && g_config.hide_known_extension)
    {
      const char *extension = strrchr(name, '.');
      if (extension && config_is_known_extension(extension + 1)) continue;
    }

    total++;

    char name_buf[NAME_LENGTH];
    strncpy(name_buf, name, NAME_LENGTH - 1);
    name_buf[NAME_LENGTH - 1] = '\0';
    e.type                    = is_dir ? FOLDER_ENTRY_TYPE_DIRECTORY : FOLDER_ENTRY_TYPE_FILE;
    format_name(name_buf, e.type);
    memcpy(e.row_text, name_buf, NAME_LENGTH - 1);
    e.row_text[NAME_LENGTH - 1] = ' ';
    if (is_dir)
    {
      memcpy(&e.row_text[NAME_LENGTH], "<DIR>", 5);
    }
    else
    {
      char size_text[6];
      format_file_size(size_text, g_file_info_block.filesize);
      memcpy(&e.row_text[NAME_LENGTH], size_text, 5);
    }
    e.row_text[ROW_TEXT_LENGTH] = '\0';

    if (mode != LOAD_FIRST)
    {
      int order = compare_entries(&e, &limit);
      if (mode == LOAD_FROM && order < 0) continue;
      if (mode == LOAD_AFTER && order <= 0) continue;
      if (mode == LOAD_BEFORE && order >= 0) continue;
    }

    window_insert(&e, mode == LOAD_BEFORE);
  }

  return total;
}

/* ------------------------------------------------------------------ */
/* window_show                                                        */
/*                                                                    */
/* Makes sure the items [low, high) are loaded.                       */
/* ------------------------------------------------------------------ */
static void window_show(uint16_t low, uint16_t high)
{
  while (low < g_window_start || high > g_window_start + g_window_count)
  {
    uint16_t end = g_window_start + g_window_count;

    if (g_window_count == 0 || (low < g_window_start && high <= WINDOW_SIZE - WINDOW_MARGIN))
    {
      load_window(LOAD_FIRST, NULL);
      g_window_start = 0;
    }
    else if (low < g_window_start)
    {
      /* Backwards: end the new window just past the requested items */
      uint16_t bound = high + WINDOW_MARGIN;
      if (bound >= end || bound < g_window_start) bound = g_window_start;
      load_window(LOAD_BEFORE, &g_store[g_order[bound - g_window_start]]);
      g_window_start = bound - g_window_count;
    }
    else
    {
      /* Forwards: start the new window just before the requested items */
      uint16_t from = low > WINDOW_MARGIN ? low - WINDOW_MARGIN : 0;
      if (from > g_window_start && from < end)
      {
        load_window(LOAD_FROM, &g_store[g_order[from - g_window_start]]);
        g_window_start = from;
      }
      else
      {
        load_window(LOAD_AFTER, &g_store[g_order[g_window_count - 1]]);
        g_window_start = end;
      }
    }

    if (g_window_count == 0) break; /* directory changed or unreadable */
  }
}

/* ------------------------------------------------------------------ */
/* load_visible_entries                                               */
/*                                                                    */
/* Fills g_visible_entries, starting at g_first_visible_index.        */
/* ------------------------------------------------------------------ */
static void load_visible_entries(void)
{
  uint16_t total = g_drive_count + g_item_count;

  if (total == 0)
    g_first_visible_index = 0;
  else if (g_first_visible_index >= total)
    g_first_visible_index = total - 1;

  uint16_t last = g_first_visible_index + MAX_ROWS;
  if (last > total) last = total;

  if (last > g_drive_count)
  {
    uint16_t low =
        g_first_visible_index > g_drive_count ? g_first_visible_index - g_drive_count : 0;
    window_show(low, last - g_drive_count);
  }

  g_visible_count = 0;
  for (uint16_t index = g_first_visible_index; index < last; index++)
  {
    if (index < g_drive_count)
    {
      g_visible_entries[g_visible_count++] = &g_drives[index];
    }
    else
    {
      uint16_t position = index - g_drive_count - g_window_start;
      if (position >= g_window_count) break;
      g_visible_entries[g_visible_count++] = &g_store[g_order[position]];
    }
  }
}

/* ------------------------------------------------------------------ */
/* entry_list_build                                                   */
/*                                                                    */
/* Builds the drive table and loads the list for the current DOS      */
/* directory, keeping the scroll position.                            */
/* ------------------------------------------------------------------ */
void entry_list_build(void)
{
  g_drive_count = 0;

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
   * 2. Count the dirs and files and load the visible part
   * ------------------------------------------------------------------ */

  g_item_count   = load_window(LOAD_FIRST, NULL);
  g_window_start = 0;
  load_visible_entries();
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
  uint8_t row = 1;

  load_visible_entries();

  for (uint8_t i = 0; i < g_visible_count; i++, row++)
  {
    draw_entry_row(g_visible_entries[i], row);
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
void entry_list_set_first_visible_index(uint16_t index)
{
  uint16_t total_count = g_drive_count + g_item_count;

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
  uint16_t total_count = g_drive_count + g_item_count;
  if (total_count <= MAX_ROWS) return;

  uint16_t next_index = g_first_visible_index + MAX_ROWS;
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
    if (g_first_visible_index + g_visible_count < g_drive_count + g_item_count)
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
  if (g_visible_count == 0 || g_selected_row == 0 || g_selected_row > g_visible_count) return false;

  if (g_visible_entries[g_selected_row - 1]->type != FOLDER_ENTRY_TYPE_FILE) return false;

  /* Files are at the end of the list, so the next item is the next file */
  uint16_t next_index = g_first_visible_index + g_selected_row;
  if (next_index >= g_drive_count + g_item_count) return false;

  if (next_index < g_first_visible_index + g_visible_count)
  {
    VDP_FILL_ATTR_NORMAL(ROW_TEXT_LENGTH, LIST_X_POSITION + 80 * g_selected_row);
    g_selected_row++;
    VDP_FILL_ATTR_BLINK(ROW_TEXT_LENGTH, LIST_X_POSITION + 80 * g_selected_row);
  }
  else
  {
    entry_list_set_first_visible_index(next_index);
    entry_list_draw();
    entry_list_highlight_first();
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