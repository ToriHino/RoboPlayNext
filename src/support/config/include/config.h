#ifndef __CONFIG_H
#define __CONFIG_H

#include <stdint.h>
#include <stdbool.h>

#define CONFIG_MAX_EXTENSION_MAPPINGS 16
#define CONFIG_MAX_KNOWN_EXTENSIONS   16
#define CONFIG_EXTENSION_NAME_SIZE    9
#define CONFIG_STARTUP_FOLDER_SIZE    64

typedef enum
{
  CONFIG_PLACE_OPL1_DEFAULT = 0, /* centre */
  CONFIG_PLACE_OPL1_LEFT,
  CONFIG_PLACE_OPL1_RIGHT
} opl1_placement_t;

typedef struct
{
  char extension[CONFIG_EXTENSION_NAME_SIZE];
  char player[CONFIG_EXTENSION_NAME_SIZE];
} rp_extension_mapping_t;

typedef struct
{
  bool                   convert_to_stereo;    /* OPL2 -> dual OPL2 */
  uint8_t                place_opl1;           /* OPL1 FM on MoonSound stereo channel placement */
  int8_t                 stereo_detune;        /* F-number offset for the right chip, -32..32 */
  bool                   percussion_to_wave;   /* Play FM percussion over Wave */
  bool                   external_midi;        /* Play MIDI on external device */
  bool                   prefer_external_opll; /* Prefer external OPLL over internal */
  bool                   disable_visualizer;   /* Skip visualizer setup and updates */
  char                   startup_drive;        /* Optional drive letter, A-P */
  char                   startup_folder[CONFIG_STARTUP_FOLDER_SIZE];
  bool                   hide_known_extension;
  uint8_t                extension_mapping_count;
  rp_extension_mapping_t extension_mappings[CONFIG_MAX_EXTENSION_MAPPINGS];
  uint8_t                known_extension_count;
  char                   known_extensions[CONFIG_MAX_KNOWN_EXTENSIONS][CONFIG_EXTENSION_NAME_SIZE];
} rp_config_t;

extern rp_config_t g_config;

void config_defaults(void);
bool config_load(void); /* false if the file is missing or unreadable; defaults stay in effect */
const char *config_find_extension_player(const char *extension);
bool        config_is_known_extension(const char *extension);

#endif /* __CONFIG_H */