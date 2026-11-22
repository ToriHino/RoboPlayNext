#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>
#include <stdbool.h>

typedef struct 
{
  bool convert_to_stereo;     /* OPL2 -> dual OPL2 */
  int8_t stereo_detune;       /* F-number offset for the right chip, -32..32 */
  bool percussion_to_wave;    /* Play FM percussion over Wave */
} rp_config_t;

extern rp_config_t g_config;

void config_defaults(void);
bool config_load(void);   /* false if the file is missing or unreadable; defaults stay in effect */

#endif