#ifndef __CONFIG_H
#define __CONFIG_H

#include <stdint.h>
#include <stdbool.h>

typedef struct 
{
  bool convert_to_stereo;     /* OPL2 -> dual OPL2 */
  int8_t stereo_detune;       /* F-number offset for the right chip, -32..32 */
  bool percussion_to_wave;    /* Play FM percussion over Wave */
  bool external_midi;         /* Play MIDI on external device */
} rp_config_t;

extern rp_config_t g_config;

void config_defaults(void);
bool config_load(void);   /* false if the file is missing or unreadable; defaults stay in effect */

#endif /* __CONFIG_H */