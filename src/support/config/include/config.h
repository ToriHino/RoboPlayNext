#ifndef __CONFIG_H
#define __CONFIG_H

#include <stdint.h>
#include <stdbool.h>

#define CONFIG_MAX_EXTENSION_MAPPINGS 8
#define CONFIG_EXTENSION_NAME_SIZE 9

typedef struct
{
  char extension[CONFIG_EXTENSION_NAME_SIZE];
  char player[CONFIG_EXTENSION_NAME_SIZE];
} rp_extension_mapping_t;

typedef struct 
{
  bool convert_to_stereo;     /* OPL2 -> dual OPL2 */
  int8_t stereo_detune;       /* F-number offset for the right chip, -32..32 */
  bool percussion_to_wave;    /* Play FM percussion over Wave */
  bool external_midi;         /* Play MIDI on external device */
  bool visualizer;            /* Show the activity visualizer */
  uint8_t extension_mapping_count;
  rp_extension_mapping_t extension_mappings[CONFIG_MAX_EXTENSION_MAPPINGS];
} rp_config_t;

extern rp_config_t g_config;

void config_defaults(void);
bool config_load(void);   /* false if the file is missing or unreadable; defaults stay in effect */
const char *config_find_extension_player(const char *extension);

#endif /* __CONFIG_H */
