/*
 * Text UI dialog related functions
 *
 */

#pragma codeseg CODE_PAGE_1
#pragma constseg CODE_PAGE_1

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include "dos2_functions.h"
#include "vdp_text80.h"

#include "config.h"
#include "msx_devices_availability.h"
#include "player_host_audio_types.h"
#include "page_mapping.h"
#include "timers.h"

#include "patterns.h"
#include "entry_list.h"
#include "dialog.h"

#define PROGRAM_VERSION "3.0"
#define YEAR            "2026"

#define PUTPNT 0xf3f8 // (WORD) Address in the keyboard buffer where a character will be written
#define GETPNT 0xf3fa // (WORD) Address in the keyboard buffer where the next character is read

volatile __at(PUTPNT) uint16_t varPUTPNT;
volatile __at(GETPNT) uint16_t varGETPNT;

extern char g_dialog_selected_path[DIALOG_SELECTED_PATH_SIZE];

/* Temporary buffers used during dialog operations. */
static char        dialog_tmp_selected_name[DOS2_MAX_PATH_SIZE];
static char        dialog_tmp_current_dir[DOS2_MAX_PATH_SIZE];
static char        dialog_tmp_tmp[128];
static const char *dialog_start_location_error;
static uint8_t     dialog_original_drive;
static char        dialog_original_directory[DOS2_MAX_PATH_SIZE];
static bool        dialog_original_location_saved;

const char authorStr[] = "\x86 RoboPlay v" PROGRAM_VERSION " by RoboSoft in " YEAR " \x87";

/* ------------------------------------------------------------------ */
/* Device status table                                                */
/*                                                                    */
/* Single source of truth for the position, length and label of every */
/* device shown in the device status panel. Used both for drawing the */
/* panel and for highlighting the devices that are in use.            */
/*                                                                    */
/* The order of the table must match DIALOG_DEVICE_ID (C89 has no     */
/* designated initializers); a compile-time check below enforces the  */
/* entry count.                                                       */
/* ------------------------------------------------------------------ */
typedef enum
{
  DIALOG_DEVICE_PSG = 0,
  DIALOG_DEVICE_MSX_MUSIC,
  DIALOG_DEVICE_MSX_AUDIO,
  DIALOG_DEVICE_MSX_MIDI,
  DIALOG_DEVICE_MOONSOUND,
  DIALOG_DEVICE_SCC,
  DIALOG_DEVICE_SFG,
  DIALOG_DEVICE_MUSIC_MODULE,
  DIALOG_DEVICE_MIDI_PAC,
  DIALOG_DEVICE_PSG_2,
  DIALOG_DEVICE_SOUNDSTAR,
  DIALOG_DEVICE_DARKY,
  DIALOG_DEVICE_PLAYSONIQ,
  DIALOG_DEVICE_MAKOTO,
  DIALOG_DEVICE_COUNT
} DIALOG_DEVICE_ID;

typedef struct
{
  uint8_t     row;
  uint8_t     column;
  uint8_t     length;
  const char *content;
  uint8_t     flag_offset; /* offsetof() the bool in MSX_DEVICES_AVAILABILITY */
} DIALOG_DEVICE_ENTRY;

/* The availability mark is drawn this many columns left of the label */
#define DIALOG_DEVICE_MARK_OFFSET 2
#define DIALOG_DEVICE_MARK        "\x97"
#define DIALOG_DEVICE_UNKNOWN     "?"

/* Stopwatch glyph: must be the last pattern in charPatterns */
#define DIALOG_TIMER_CHAR ((char) (FIRST_CUSTOM_CHAR + sizeof(charPatterns) / 8 - 1))

/* The length is derived from the string literal, so it cannot get out of sync */
#define DIALOG_DEVICE_ENTRY_INIT(row, column, text, member)                                        \
  {(row), (column), (uint8_t) (sizeof(text) - 1), (text),                                          \
   (uint8_t) offsetof(MSX_DEVICES_AVAILABILITY, member)}

static const DIALOG_DEVICE_ENTRY dialog_device_table[] = {
    DIALOG_DEVICE_ENTRY_INIT(3, 67, "PSG", psg_available), /* DIALOG_DEVICE_PSG          */
    DIALOG_DEVICE_ENTRY_INIT(4, 67, "MSX-MUSIC", msx_music_available), /* DIALOG_DEVICE_MSX_MUSIC */
    DIALOG_DEVICE_ENTRY_INIT(5, 67, "MSX-AUDIO", msx_audio_available), /* DIALOG_DEVICE_MSX_AUDIO */
    DIALOG_DEVICE_ENTRY_INIT(6, 67, "MSX-MIDI", msx_midi_available),   /* DIALOG_DEVICE_MSX_MIDI */
    DIALOG_DEVICE_ENTRY_INIT(7, 67, "MoonSound", moonsound_available), /* DIALOG_DEVICE_MOONSOUND */
    DIALOG_DEVICE_ENTRY_INIT(8, 67, "SCC", scc_available),       /* DIALOG_DEVICE_SCC          */
    DIALOG_DEVICE_ENTRY_INIT(9, 67, "SFG-01/05", sfg_available), /* DIALOG_DEVICE_SFG          */
    DIALOG_DEVICE_ENTRY_INIT(10, 67, "Music-Module",
                             music_module_available), /* DIALOG_DEVICE_MUSIC_MODULE */
    DIALOG_DEVICE_ENTRY_INIT(11, 67, "MIDI-PAC", midi_pac_available), /* DIALOG_DEVICE_MIDI_PAC */
    DIALOG_DEVICE_ENTRY_INIT(12, 67, "Second PSG", psg_2_available),  /* DIALOG_DEVICE_PSG_2 */
    DIALOG_DEVICE_ENTRY_INIT(13, 67, "SoundStar",
                             soundstar_available),              /* DIALOG_DEVICE_SOUNDSTAR    */
    DIALOG_DEVICE_ENTRY_INIT(14, 67, "Darky", darky_available), /* DIALOG_DEVICE_DARKY        */
    DIALOG_DEVICE_ENTRY_INIT(15, 67, "PlaySoniq",
                             playsoniq_available),               /* DIALOG_DEVICE_PLAYSONIQ    */
    DIALOG_DEVICE_ENTRY_INIT(16, 67, "Makoto", makoto_available) /* DIALOG_DEVICE_MAKOTO       */
};

/* Fails to compile (negative array size) if table and enum drift apart */
typedef char dialog_device_table_size_check
    [(sizeof(dialog_device_table) / sizeof(dialog_device_table[0]) == DIALOG_DEVICE_COUNT) ? 1
                                                                                           : -1];

#define DIALOG_LOADING_STATUS_COLUMN    20
#define DIALOG_LOADING_STATUS_FIRST_ROW 10
#define DIALOG_LOADING_STATUS_WIDTH     44
#define DIALOG_LOADING_STATUS_MAX_LINES 4
#define DIALOG_LOADING_STATUS_LAST_ROW                                                             \
  (DIALOG_LOADING_STATUS_FIRST_ROW + DIALOG_LOADING_STATUS_MAX_LINES - 1)
#define DIALOG_LOADING_STATUS_NO_ACTIVE_ROW 0xFF

#define DIALOG_SONG_DESCRIPTION_FIRST_ROW (DIALOG_LOADING_STATUS_LAST_ROW + 2)
#define DIALOG_SONG_DESCRIPTION_LAST_ROW  18

static uint8_t dialog_loading_status_next_row   = DIALOG_LOADING_STATUS_FIRST_ROW;
static uint8_t dialog_loading_status_active_row = DIALOG_LOADING_STATUS_NO_ACTIVE_ROW;
static uint8_t dialog_loading_status_length;
static char    dialog_loading_status_text[DIALOG_LOADING_STATUS_WIDTH];

/* ------------------------------------------------------------------ */
/* Used-device rules                                                  */
/*                                                                    */
/* Each rule links a UI device to one field of the player's audio     */
/* selection: when that field holds the given value, the device is    */
/* highlighted. A device may appear in several rules (e.g. when more  */
/* than one backend value drives the same hardware).                  */
/*                                                                    */
/* The field is addressed by offset and size, so it works for the    */
/* enum members of PLAYER_HOST_AUDIO_SELECTION whatever size the      */
/* compiler gives them (1 or 2 bytes; no bit-fields).                 */
/* ------------------------------------------------------------------ */
typedef struct
{
  uint8_t  device; /* DIALOG_DEVICE_ID */
  uint8_t  field_offset;
  uint8_t  field_size;
  uint16_t value;
} DIALOG_USED_RULE;

#define DIALOG_USED_RULE_INIT(device, member, val)                                                 \
  {(uint8_t) (device), (uint8_t) offsetof(PLAYER_HOST_AUDIO_SELECTION, member),                    \
   (uint8_t) sizeof(((PLAYER_HOST_AUDIO_SELECTION *) 0)->member), (uint16_t) (val)}

static const DIALOG_USED_RULE dialog_used_rules[] = {
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_PSG, psg_backend, PSG_BACKEND_SINGLE),
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_PSG, psg_backend, PSG_BACKEND_DUAL),
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_MSX_MUSIC, opll_backend, OPLL_BACKEND_MSX_MUSIC),
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_MSX_AUDIO, opl_backend, OPL_BACKEND_MSX_AUDIO),
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_MSX_AUDIO, adpcm_backend, ADPCM_BACKEND_MSX_AUDIO),
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_MOONSOUND, opl_backend, OPL_BACKEND_MOONSOUND),
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_MSX_MIDI, midi_backend, MIDI_BACKEND_MSX_MIDI),
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_MIDI_PAC, midi_backend, MIDI_BACKEND_MIDI_PAC),
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_MUSIC_MODULE, midi_backend, MIDI_BACKEND_MUSIC_MODULE),
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_SFG, opm_backend, OPM_BACKEND_SFG),
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_PSG_2, psg_backend, PSG_BACKEND_DUAL),
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_SOUNDSTAR, saa1099_backend, SAA1099_BACKEND_SOUNDSTAR),
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_SCC, scc_backend, SCC_BACKEND_KONAMI),
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_DARKY, psg_backend, PSG_BACKEND_DARKY),
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_PLAYSONIQ, sid_backend, SID_BACKEND_PLAYSONIQ),
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_MAKOTO, opna_backend, OPNA_BACKEND_MAKOTO),
    DIALOG_USED_RULE_INIT(DIALOG_DEVICE_MOONSOUND, sid_backend, SID_BACKEND_MOONSOUND)};

#define DIALOG_USED_RULE_COUNT (sizeof(dialog_used_rules) / sizeof(dialog_used_rules[0]))

/* ------------------------------------------------------------------ */
static const char *dialog_save_and_apply_start_location(void)
{
  dialog_original_drive = dos2_get_current_drive();
  if (dos2_get_current_directory(0, dialog_original_directory) != _OK)
    return "Could not save original directory";
  dialog_original_directory[DOS2_MAX_PATH_SIZE - 1] = '\0';
  dialog_original_location_saved                    = true;

  uint8_t target_drive  = dialog_original_drive;
  bool    drive_changed = false;

  if (g_config.startup_drive != '\0')
  {
    target_drive = (uint8_t) (g_config.startup_drive - 'A');
    if (!(dos2_get_login_vector() & (uint16_t) (1U << target_drive)))
      return "Startup drive is unavailable";

    if (target_drive != dialog_original_drive)
    {
      dos2_set_current_drive(target_drive);
      drive_changed = true;
    }
  }

  if (g_config.startup_folder[0] != '\0' &&
      dos2_change_current_directory(g_config.startup_folder) != _OK)
  {
    if (drive_changed) dos2_set_current_drive(dialog_original_drive);
    return "Startup folder is unavailable";
  }

  return 0;
}

void dialog_restore_start_location(void)
{
  if (!dialog_original_location_saved) return;

  dos2_set_current_drive(dialog_original_drive);
  if (dos2_change_current_directory(dialog_original_directory[0] != '\0' ? dialog_original_directory
                                                                         : "\\") != _OK)
    dialog_show_message("Could not restore original directory");
  dialog_original_location_saved = false;
}

/* ------------------------------------------------------------------ */
/* dialog_init                                                        */
/*                                                                    */
/* Initializes the dialog system. This function sets up the necessary */
/* resources and configurations for the dialog rendering.             */
/* ------------------------------------------------------------------ */
void dialog_init(void)
{
  // Switch to SCREEN 0, 80 chars wide
  vdp_init80();

  // Clear the screen first to avoid any visual artifacts
  vdp_cls();

  // Load custom character patterns into VRAM
  const int      BYTES_PER_CHAR = 8;
  const uint16_t total_bytes    = (uint16_t) sizeof(charPatterns);
  const uint16_t patternsBase   = 0x1000;
  const uint16_t dest           = patternsBase + (FIRST_CUSTOM_CHAR * BYTES_PER_CHAR);
  vdp_ram_to_vram(dest, (const uint8_t *) charPatterns, total_bytes);

  // Set the highlighted text attribute to a default value (yellow on blue background)
  vdp_set_colors(0x4bf4);

  dialog_start_location_error = dialog_save_and_apply_start_location();
}

/* ------------------------------------------------------------------ */
/* dialog_draw_main                                                   */
/*                                                                    */
/* Draws the main dialog on the screen. This function is responsible  */
/* for rendering the main user interface elements of the application. */
/* ------------------------------------------------------------------ */
void dialog_draw_main(void)
{
  VDP_HLINE_AT(0, 0, 80, '\x80');
  VDP_HLINE_AT(0, 19, 80, '\x80');
  VDP_HLINE_AT(0, 23, 80, '\x80');

  VDP_VLINE_AT(0, 0, 24, '\x81');
  VDP_VLINE_AT(79, 0, 24, '\x81');

  vdp_write_byte('\x82', 0);
  vdp_write_byte('\x83', 79);
  vdp_write_byte('\x84', 23 * 80);
  vdp_write_byte('\x85', 23 * 80 + 79);
  vdp_write_byte('\x93', 19 * 80);
  vdp_write_byte('\x94', 19 * 80 + 79);

  /* Vertical separator between file browser and info panel */
  VDP_VLINE_AT(19, 0, 19, '\x16');
  vdp_write_byte('\x96', 19);
  vdp_write_byte('\x95', 19 * 80 + 19);

  /* Horizontal separator between memory info and info panel */
  VDP_HLINE_AT(20, 2, 59, '\x17');

  /* Vertical seperator between file browser and detection info */
  VDP_VLINE_AT(64, 3, 16, '\x16');
  vdp_write_byte('\x98', 2 * 80 + 64);
  vdp_write_byte('\x95', 19 * 80 + 64);

  /* Horizontal separator below visualizer */
  VDP_HLINE_AT(DIALOG_LOADING_STATUS_COLUMN, DIALOG_LOADING_STATUS_FIRST_ROW - 1,
               DIALOG_LOADING_STATUS_WIDTH, '\x17');

  /* Horizontal separator below status field */
  VDP_HLINE_AT(DIALOG_LOADING_STATUS_COLUMN, DIALOG_LOADING_STATUS_LAST_ROW + 1,
               DIALOG_LOADING_STATUS_WIDTH, '\x17');

  /* Author of RoboPlay */
  VDP_PRINT_AT(41, 23, sizeof(authorStr) - 1, authorStr); // TODO

  /* Labels for player info panel */
  VDP_PRINT_AT(2, 20, 7, "Player:");
  VDP_PRINT_AT(2, 21, 7, "Title :");
  VDP_PRINT_AT(2, 22, 7, "Author:");
}

/* ------------------------------------------------------------------ */
/* dialog_draw_current_path                                           */
/*                                                                    */
/* Draws the current drive and directory path in the file browser     */
/* section of the dialog.                                             */
/* ------------------------------------------------------------------ */
void dialog_draw_current_path(void)
{
  VDP_HLINE_AT(1, 0, 78, '\x80');
  vdp_write_byte('\x96', 19);

  VDP_PRINT_AT(2, 0, 2, "\x86 ");
  vdp_putch(dos2_get_current_drive() + 'A');
  vdp_print(2, ":\\");

  char current_dir[DOS2_MAX_PATH_SIZE];
  dos2_get_current_directory(0, current_dir);
  vdp_print(strlen(current_dir), current_dir);
  vdp_print(2, " \x87");
}

/* ------------------------------------------------------------------ */
/* dialog_draw_file_list                                              */
/*                                                                    */
/* Draws the list of drives, directories, and files in the file       */
/* browser section of the dialog. This function retrieves the current */
/* directory contents and renders them on the screen.                 */
/* ------------------------------------------------------------------ */
static void dialog_draw_file_list_on_entry_list_page(void)
{
  entry_list_build();
  entry_list_set_first_visible_index(0);
  entry_list_draw();
  entry_list_highlight_first();
  dialog_draw_current_path();
}

void dialog_draw_file_list(void)
{
  page_mapping_activate_entry_list_page();
  dialog_draw_file_list_on_entry_list_page();
  page_mapping_restore_application_page_2();
  if (dialog_start_location_error)
  {
    dialog_show_message(dialog_start_location_error);
    dialog_start_location_error = 0;
  }
}

/* ------------------------------------------------------------------ */
/* dialog_refresh_file_list                                           */
/*                                                                    */
/* Refreshes the file list in the dialog. This function rebuilds the  */
/* list of drives, directories, and files based on the current        */
/* working directory only.															              */
/* ------------------------------------------------------------------ */
void dialog_refresh_file_list(void)
{
  page_mapping_activate_entry_list_page();
  entry_list_build();
  page_mapping_restore_application_page_2();
}

/* ------------------------------------------------------------------ */
/* dialog_path_append                                                 */
/*                                                                    */
/* Appends src to dst at offset *pos and keeps dst NUL terminated.    */
/* Never writes beyond dst_size bytes. With stop_at_space the copy    */
/* ends at the first space (used for space padded directory names).   */
/* ------------------------------------------------------------------ */
static void dialog_path_append(char *dst, uint8_t dst_size, uint8_t *pos, const char *src,
                               bool stop_at_space)
{
  uint8_t i = *pos;

  while (*src && i < dst_size - 1)
  {
    if (stop_at_space && *src == ' ') break;
    dst[i++] = *src++;
  }

  dst[i] = '\0';
  *pos   = i;
}

/* ------------------------------------------------------------------ */
/* dialog_set_selected_path                                           */
/*                                                                    */
/* Builds the full path for the currently selected file.              */
/* ------------------------------------------------------------------ */
static void dialog_set_selected_path(void)
{
  const char *name = entry_list_get_selected_name();

  uint8_t n = 0;
  while (*name && n < sizeof(dialog_tmp_selected_name) - 1)
  {
    if (*name != ' ') dialog_tmp_selected_name[n++] = *name;
    name++;
  }

  dialog_tmp_selected_name[n] = '\0';

  dialog_tmp_selected_name[sizeof(dialog_tmp_selected_name) - 1] = '\0';
  dos2_get_current_directory(0, dialog_tmp_current_dir);

  uint8_t pos = 3;

  dialog_tmp_tmp[0] = (char) (dos2_get_current_drive() + 'A');
  dialog_tmp_tmp[1] = ':';
  dialog_tmp_tmp[2] = '\\';
  dialog_tmp_tmp[3] = '\0';
  if (dialog_tmp_current_dir[0] != '\0')
  {
    dialog_path_append(dialog_tmp_tmp, sizeof(dialog_tmp_tmp), &pos, dialog_tmp_current_dir, false);
    dialog_path_append(dialog_tmp_tmp, sizeof(dialog_tmp_tmp), &pos, "\\", false);
  }
  dialog_path_append(dialog_tmp_tmp, sizeof(dialog_tmp_tmp), &pos, dialog_tmp_selected_name, false);

  memset(g_dialog_selected_path, 0, sizeof(g_dialog_selected_path));
  strncpy(g_dialog_selected_path, dialog_tmp_tmp, sizeof(g_dialog_selected_path) - 1);
}

/* ------------------------------------------------------------------ */
/* dialog_select_next_file                                            */
/*                                                                    */
/* Advances the file-list selection and updates the selected path.     */
/* ------------------------------------------------------------------ */
bool dialog_select_next_file(void)
{
  bool selected;

  page_mapping_activate_entry_list_page();
  selected = entry_list_select_next_file();
  if (selected) dialog_set_selected_path();
  page_mapping_restore_application_page_2();

  return selected;
}

/* ------------------------------------------------------------------ */
/* change_to_selected_dir                                             */
/*                                                                    */
/* Changes the current working directory to the selected directory.   */
/* This function handles the logic for changing directories,          */
/* including handling the ".." (parent directory) case and            */
/* constructing the new directory path based on the current directory */
/* and the selected directory name.                                   */
/* ------------------------------------------------------------------ */
void change_to_selected_dir(const char *name)
{
  if (strncmp(name, "..", 2) == 0)
  {
    dos2_change_current_directory("..");
    return;
  }

  char    new_dir[DOS2_MAX_PATH_SIZE];
  char    current_dir[DOS2_MAX_PATH_SIZE];
  uint8_t pos = 3;

  dos2_get_current_directory(0, current_dir);
  current_dir[DOS2_MAX_PATH_SIZE - 1] = '\0';

  new_dir[0] = dos2_get_current_drive() + 'A';
  new_dir[1] = ':';
  new_dir[2] = '\\';
  new_dir[3] = '\0';

  if (current_dir[0] != '\0')
  {
    dialog_path_append(new_dir, sizeof(new_dir), &pos, current_dir, false);
    dialog_path_append(new_dir, sizeof(new_dir), &pos, "\\", false);
  }

  /* Directory names are space padded in the entry list: stop at the padding */
  dialog_path_append(new_dir, sizeof(new_dir), &pos, name, true);

  dos2_change_current_directory(new_dir);
}

/* ------------------------------------------------------------------ */
/* dialog_handle_key                                                  */
/*                                                                    */
/* Processes a single key input and performs the corresponding action */
/* based on the key pressed. This function handles navigation through */
/* the file list, selection of drives and directories, and exiting    */
/* the dialog. It returns true if the caller should exit the dialog,  */
/* and false otherwise.                                               */
/* ------------------------------------------------------------------ */
static bool dialog_handle_entry_list_key(int key)
{
  if (key == DIALOG_KEY_UP)
  {
    entry_list_highlight_previous();
  }
  else if (key == DIALOG_KEY_DOWN)
  {
    entry_list_highlight_next();
  }
  else if (key == DIALOG_KEY_LEFT)
  {
    entry_list_scroll_page_up();
    entry_list_draw();
    entry_list_highlight_first();
  }
  else if (key == DIALOG_KEY_RIGHT)
  {
    entry_list_scroll_page_down();
    entry_list_draw();
    entry_list_highlight_last();
  }
  else if (key == DIALOG_KEY_HOME)
  {
    entry_list_set_first_visible_index(0);
    entry_list_draw();
    entry_list_highlight_first();
  }
  else if (key == DIALOG_KEY_BACKSPACE)
  {
    /* Same as selecting "..", ignored in the root directory */
    dos2_get_current_directory(0, dialog_tmp_current_dir);
    if (dialog_tmp_current_dir[0] != '\0')
    {
      change_to_selected_dir("..");
      dialog_draw_file_list_on_entry_list_page();
    }
  }
  else if (key == DIALOG_KEY_ENTER)
  {
    if (entry_list_get_selected_type() == FOLDER_ENTRY_TYPE_DRIVE)
    {
      uint8_t drive = entry_list_get_selected_name()[0] - 'A';
      dos2_set_current_drive(drive);
      dialog_draw_file_list_on_entry_list_page();
    }
    else if (entry_list_get_selected_type() == FOLDER_ENTRY_TYPE_DIRECTORY)
    {
      change_to_selected_dir(entry_list_get_selected_name());
      dialog_draw_file_list_on_entry_list_page();
    }
    else if (entry_list_get_selected_type() == FOLDER_ENTRY_TYPE_FILE)
    {
      dialog_set_selected_path();

      /* Indicate to caller that dialog should exit so the application
       * can use `dialog_get_selected_path()` to retrieve the path. */
      return true;
    }
  }

  return false;
}

/* ------------------------------------------------------------------ */
/* dialog_process_key                                                 */
/*                                                                    */
/* Processes a single key (non-blocking). The caller decides where    */
/* the key comes from: the BIOS keyboard buffer when idle (see        */
/* dialog_poll), or the keyboard matrix while a song is playing.      */
/* Pass 0 when there is no key; that is a no-op.                      */
/* ------------------------------------------------------------------ */
DIALOG_RESULT dialog_process_key(int key)
{
  bool selected;

  if (key == 'q' || key == 'Q')
  {
    /* Clear the selected path buffer */
    g_dialog_selected_path[0] = '\0';
    return DIALOG_RESULT_QUIT;
  }

  /* Space selects, just like return */
  if (key == ' ') key = DIALOG_KEY_ENTER;

  if (key != DIALOG_KEY_UP && key != DIALOG_KEY_DOWN && key != DIALOG_KEY_LEFT &&
      key != DIALOG_KEY_RIGHT && key != DIALOG_KEY_HOME && key != DIALOG_KEY_ENTER &&
      key != DIALOG_KEY_BACKSPACE)
  {
    return DIALOG_RESULT_NONE;
  }

  page_mapping_activate_entry_list_page();
  selected = dialog_handle_entry_list_key(key);
  page_mapping_restore_application_page_2();

  return selected ? DIALOG_RESULT_FILE_SELECTED : DIALOG_RESULT_NONE;
}

/* ------------------------------------------------------------------ */
/* dialog_poll                                                        */
/*                                                                    */
/* Non-blocking: checks the BIOS keyboard buffer once and handles at  */
/* most one key. Only usable while the BIOS interrupt (keyboard scan) */
/* is running, i.e. when no song is playing. Call it from the main    */
/* loop of the application.                                           */
/* ------------------------------------------------------------------ */
DIALOG_RESULT dialog_poll(void)
{
  if (varPUTPNT != varGETPNT)
  {
    char key = dos2_direct_console_io();
    return dialog_process_key((int) key);
  }

  return DIALOG_RESULT_NONE;
}

/* ------------------------------------------------------------------ */
/* dialog_device_is_available                                         */
/*                                                                    */
/* Reads the availability flag of a table entry. Every member of      */
/* MSX_DEVICES_AVAILABILITY is a bool, so it is addressed via the     */
/* offset stored in the table.                                        */
/* ------------------------------------------------------------------ */
bool dialog_device_is_available(const MSX_DEVICES_AVAILABILITY *const availability,
                                const DIALOG_DEVICE_ENTRY            *entry)
{
  return *((const bool *) ((const uint8_t *) availability + entry->flag_offset));
}

/* ------------------------------------------------------------------ */
/* dialog_draw_timer_mark                                             */
/*                                                                    */
/* Draws a stopwatch behind the device that provides the timer.       */
/* ------------------------------------------------------------------ */
static void dialog_draw_timer_mark(void)
{
  const DIALOG_DEVICE_ENTRY *entry;
  uint8_t                    id;

  switch (timers_select_backend())
  {
  case TIMER_BACKEND_MOONSOUND:
    id = DIALOG_DEVICE_MOONSOUND;
    break;
  case TIMER_BACKEND_MSX_AUDIO:
    id = DIALOG_DEVICE_MSX_AUDIO;
    break;
  case TIMER_BACKEND_SFG:
    id = DIALOG_DEVICE_SFG;
    break;
  case TIMER_BACKEND_MAKOTO:
    id = DIALOG_DEVICE_MAKOTO;
    break;
  default:
    return;
  }

  entry = &dialog_device_table[id];
  vdp_write_byte(DIALOG_TIMER_CHAR, entry->row * 80 + entry->column + entry->length + 1);
}

/* ------------------------------------------------------------------ */
/* dialog_draw_device_status                                          */
/*                                                                    */
/* Draws the list of MSX devices and whether each one is detected.    */
/* ------------------------------------------------------------------ */
void dialog_draw_device_status(const MSX_DEVICES_AVAILABILITY *const availability)
{
  uint8_t i;

  if (!availability)
  {
    return;
  }

  for (i = 0; i < DIALOG_DEVICE_COUNT; i++)
  {
    const DIALOG_DEVICE_ENTRY *entry = &dialog_device_table[i];

    VDP_PRINT_AT(entry->column, entry->row, entry->length, entry->content);
    vdp_locate(entry->column - DIALOG_DEVICE_MARK_OFFSET, entry->row);
    if (dialog_device_is_available(availability, entry))
    {
      vdp_print(1, DIALOG_DEVICE_MARK);
    }
    else if (i == DIALOG_DEVICE_PSG_2)
    {
      vdp_print(1, DIALOG_DEVICE_UNKNOWN);
    }
  }

  dialog_draw_timer_mark();
}

/* ------------------------------------------------------------------ */
/* dialog_highlight_device                                            */
/*                                                                    */
/* Highlights (blinks) the label of a single device in the panel,     */
/* using the position and length from the device table.               */
/* ------------------------------------------------------------------ */
void dialog_highlight_device(uint8_t id)
{
  const DIALOG_DEVICE_ENTRY *entry = &dialog_device_table[id];

  VDP_FILL_ATTR_BLINK(entry->length, entry->column + 80 * entry->row);
}

/* ------------------------------------------------------------------ */
/* dialog_selection_value                                             */
/*                                                                    */
/* Reads the selection field a rule refers to (1 or 2 bytes, little   */
/* endian as on the Z80).                                             */
/* ------------------------------------------------------------------ */
uint16_t dialog_selection_value(const PLAYER_HOST_AUDIO_SELECTION *const selection,
                                const DIALOG_USED_RULE                  *rule)
{
  const uint8_t *p = (const uint8_t *) selection + rule->field_offset;

  if (rule->field_size == 1)
  {
    return p[0];
  }
  return (uint16_t) p[0] | ((uint16_t) p[1] << 8);
}

/* ------------------------------------------------------------------ */
/* dialog_show_used_devices                                           */
/*                                                                    */
/* Shows used devices by highlighting these on the UI                 */
/* ------------------------------------------------------------------ */
void dialog_show_used_devices(const PLAYER_HOST_AUDIO_SELECTION *const selection)
{
  uint8_t i;

  if (!selection)
  {
    return;
  }

  for (i = 0; i < DIALOG_USED_RULE_COUNT; i++)
  {
    const DIALOG_USED_RULE *rule = &dialog_used_rules[i];

    if (dialog_selection_value(selection, rule) == rule->value)
    {
      dialog_highlight_device(rule->device);
    }
  }
}

/* ------------------------------------------------------------------ */
/* dialog_reset_used_devices                                          */
/*                                                                    */
/* Resets all device labels in the device panel back to the normal    */
/* attribute, removing any highlight set by dialog_show_used_devices. */
/* ------------------------------------------------------------------ */
void dialog_reset_used_devices(void)
{
  uint8_t i;

  for (i = 0; i < DIALOG_DEVICE_COUNT; i++)
  {
    const DIALOG_DEVICE_ENTRY *entry = &dialog_device_table[i];

    VDP_FILL_ATTR_NORMAL(entry->length, entry->column + 80 * entry->row);
  }
}

/* ------------------------------------------------------------------ */
/* dialog_draw_memory_info                                            */
/*                                                                    */
/* Draws the total free memory information in the info panel section  */
/* of the dialog. This function updates the displayed memory          */
/* information based on the provided total and used RAM in KB.        */
/* ------------------------------------------------------------------ */
void dialog_draw_memory_info(uint16_t total_ram_in_kb, uint16_t used_ram_in_kb)
{
  VDP_PRINT_AT(24, 1, 30, "Total free song memory found: ");
  vdp_print_uint(total_ram_in_kb);
  vdp_print(13, "KB / In use: ");
  vdp_print_uint(used_ram_in_kb);
  vdp_print(4, "KB  ");
}

/* ------------------------------------------------------------------ */
/* dialog_clear_player_info                                           */
/*                                                                    */
/* Clears the player information (player name, title, author) in the  */
/* info panel section of the dialog. This function clears the         */
/* displayed player information. */
/* ------------------------------------------------------------------ */
void dialog_clear_player_info(void)
{
  VDP_HLINE_AT(10, 20, 69, ' ');
  VDP_HLINE_AT(10, 21, 69, ' ');
  VDP_HLINE_AT(10, 22, 69, ' ');
}

/* ------------------------------------------------------------------ */
/* dialog_draw_player_info                                            */
/*                                                                    */
/* Draws the player information (player name, title, author) in the   */
/* info panel section of the dialog. This function updates the        */
/* displayed player information based on the provided parameters.     */
/* ------------------------------------------------------------------ */
void dialog_draw_player_info(const char *player, const char *title, const char *author)
{
  // Clear previous info
  dialog_clear_player_info();

  // Draw new info
  VDP_PRINT_AT(10, 20, strlen(player), player);
  VDP_PRINT_AT(10, 21, strlen(title), title);
  VDP_PRINT_AT(10, 22, strlen(author), author);
}

/* ------------------------------------------------------------------ */
/* dialog_draw_song_description                                       */
/*                                                                    */
/* Draws a wrapped song description below the loading-status area.    */
/* ------------------------------------------------------------------ */
void dialog_draw_song_description(const char *description)
{
  uint8_t row;
  uint8_t length;
  char    line[DIALOG_LOADING_STATUS_WIDTH];

  if (!description) description = "";

  for (row = DIALOG_SONG_DESCRIPTION_FIRST_ROW; row <= DIALOG_SONG_DESCRIPTION_LAST_ROW; row++)
  {
    length = 0;
    while (*description && *description != '\n' && length < sizeof(line))
      line[length++] = *description++;
    if (*description == '\n') description++;

    VDP_HLINE_AT(DIALOG_LOADING_STATUS_COLUMN, row, DIALOG_LOADING_STATUS_WIDTH, ' ');
    if (length)
    {
      vdp_locate(DIALOG_LOADING_STATUS_COLUMN, row);
      vdp_print(length, line);
    }
  }
}

/* ------------------------------------------------------------------ */
/* dialog_tart_loading_status                                         */
/*                                                                    */
/* Displays the begin of a loading message below the visualizer.      */
/* ------------------------------------------------------------------ */
void dialog_start_loading_status(const char *prefix, const char *filename)
{
  uint8_t     column = DIALOG_LOADING_STATUS_COLUMN;
  uint8_t     row;
  const char *name = filename;
  const char *p;
  uint8_t     length = 0;

  if (!prefix) prefix = "";
  if (!filename) filename = "";

  for (p = filename; *p; p++)
  {
    if (*p == '\\' || *p == '/') name = p + 1;
  }

  if (dialog_loading_status_next_row > DIALOG_LOADING_STATUS_LAST_ROW)
  {
    dialog_clear_loading_status();
  }

  row                              = dialog_loading_status_next_row++;
  dialog_loading_status_active_row = row;

  while (*prefix && length < sizeof(dialog_loading_status_text))
    dialog_loading_status_text[length++] = *prefix++;
  while (*name && length < sizeof(dialog_loading_status_text))
    dialog_loading_status_text[length++] = *name++;
  dialog_loading_status_length = length;

  VDP_HLINE_AT(DIALOG_LOADING_STATUS_COLUMN, row, DIALOG_LOADING_STATUS_WIDTH, ' ');
  while (length)
  {
    vdp_locate(column++, row);
    vdp_putch(dialog_loading_status_text[dialog_loading_status_length - length]);
    length--;
  }
}

/* ------------------------------------------------------------------ */
/* dialog_finish_loading_status                                       */
/*                                                                    */
/* Appends " ...Done" or " ...Failed" to the most recently displayed  */
/* loading status line.                                               */
/* ------------------------------------------------------------------ */
void dialog_finish_loading_status(bool success)
{
  static const char done_text[]   = " ...Done";
  static const char failed_text[] = " ...Failed";
  const char       *suffix        = success ? done_text : failed_text;
  uint8_t           suffix_length = success ? sizeof(done_text) - 1 : sizeof(failed_text) - 1;
  uint8_t           row           = dialog_loading_status_active_row;
  uint8_t           length        = dialog_loading_status_length;

  if (row == DIALOG_LOADING_STATUS_NO_ACTIVE_ROW) return;

  if (length > DIALOG_LOADING_STATUS_WIDTH - suffix_length)
    length = DIALOG_LOADING_STATUS_WIDTH - suffix_length;

  VDP_HLINE_AT(DIALOG_LOADING_STATUS_COLUMN, row, DIALOG_LOADING_STATUS_WIDTH, ' ');
  VDP_PRINT_AT(DIALOG_LOADING_STATUS_COLUMN, row, length, dialog_loading_status_text);
  VDP_PRINT_AT(DIALOG_LOADING_STATUS_COLUMN + length, row, suffix_length, suffix);

  dialog_loading_status_active_row = DIALOG_LOADING_STATUS_NO_ACTIVE_ROW;
}

/* ------------------------------------------------------------------ */
/* dialog_clear_loading_status                                        */
/*                                                                    */
/* Clears the loading message below the visualizer.                   */
/* ------------------------------------------------------------------ */
void dialog_clear_loading_status(void)
{
  uint8_t row;

  for (row = DIALOG_LOADING_STATUS_FIRST_ROW; row <= DIALOG_LOADING_STATUS_LAST_ROW; row++)
    VDP_HLINE_AT(DIALOG_LOADING_STATUS_COLUMN, row, DIALOG_LOADING_STATUS_WIDTH, ' ');

  dialog_loading_status_next_row   = DIALOG_LOADING_STATUS_FIRST_ROW;
  dialog_loading_status_active_row = DIALOG_LOADING_STATUS_NO_ACTIVE_ROW;
  dialog_loading_status_length     = 0;
}

/* ------------------------------------------------------------------ */
/* dialog_clear_song_description                                      */
/*                                                                    */
/* Clears the song description without touching its separator.        */
/* ------------------------------------------------------------------ */
void dialog_clear_song_description(void)
{
  uint8_t row;

  for (row = DIALOG_SONG_DESCRIPTION_FIRST_ROW; row <= DIALOG_SONG_DESCRIPTION_LAST_ROW; row++)
    VDP_HLINE_AT(DIALOG_LOADING_STATUS_COLUMN, row, DIALOG_LOADING_STATUS_WIDTH, ' ');
}

/* ------------------------------------------------------------------ */
/* dialog_show_message                                                */
/*                                                                    */
/* Shows the provided message in a designated area of the dialog.     */
/* ------------------------------------------------------------------ */
void dialog_show_message(const char *message)
{
  // Clear the area where the message will be displayed
  VDP_HLINE_AT(1, 23, 78, ' ');

  // Display the message at the bottom of the screen
  VDP_PRINT_AT(1, 23, strlen(message), message);
}