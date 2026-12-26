/*
 * DRO: DOSBox Raw OPL player implementation for RoboPlay
 */

#ifndef __DRO_H
#define __DRO_H

#include <stdint.h>

/* =========================================================
 * Constants
 * ========================================================= */

#define DRO1_HARDWARE_TYPE_OPL2      0
#define DRO1_HARDWARE_TYPE_OPL3      1
#define DRO1_HARDWARE_TYPE_DUAL_OPL2 2

#define DRO2_HARDWARE_TYPE_OPL2      0
#define DRO2_HARDWARE_TYPE_DUAL_OPL2 1
#define DRO2_HARDWARE_TYPE_OPL3      2

// Supported DRO file types
typedef enum
{
  DRO_TYPE_0_1,
  DRO_TYPE_2_0
} DRO_TYPE;

/* =========================================================
 * Data structures
 * ========================================================= */

// Structure representing the generic part of the header of a .dro file
typedef struct
{
  char     signature[8];
  uint16_t version_major;
  uint16_t version_minor;
} DRO_HEADER;

// Structure representing the header of a .dro 1.0 or 1.1 file
typedef struct
{
  uint32_t length_ms;
  uint32_t length_bytes;
  uint8_t  hardware_type;
  uint8_t  hardware_extra[3];
} DRO1_HEADER;

// Structure representing the header of a .dro 2.0 file
typedef struct
{
  uint32_t length_pairs;
  uint32_t length_ms;
  uint8_t  hardware_type;
  uint8_t  format;
  uint8_t  compression;
  uint8_t  short_delay_code;
  uint8_t  long_delay_code;
  uint8_t  code_map_length;
} DRO2_HEADER;

/* =========================================================
 * Player Globals
 * ========================================================= */

static DRO_TYPE g_dro_type;

static DRO_HEADER  g_dro_header;
static DRO1_HEADER g_dro1_header;
static DRO2_HEADER g_dro2_header;

static uint8_t g_code_map[256];

static uint8_t g_segment_list[256];
static uint8_t g_segment_index;

static uint16_t g_delay_counter;
static uint32_t g_index_pointer;

static uint8_t *g_song_data;

static bool g_high_opl_chip;

/* =========================================================
 * Function declarations
 * ========================================================= */

uint8_t get_next_data_byte(void);

void handle_dro_1_update(void);
void handle_dro_2_update(void);

#endif /* __DRO_H */