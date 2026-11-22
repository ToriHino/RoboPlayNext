/*
 * RAW: RAW OPL capture player implementation for RoboPlay
 */

#ifndef __RAW_H
#define __RAW_H

#include <stdbool.h>
#include <stdint.h>

/* =========================================================
 * Constants
 * ========================================================= */

#define RAW_DELAY     0x00
#define RAW_CONTROL   0x02
#define RAW_END       0xff

#define RAW_CONTROL_TYPE_CLOCK        0x00
#define RAW_CONTROL_TYPE_FIRST_OPL    0x01
#define RAW_CONTROL_TYPE_SECOND_OPL   0x02

/* Number of records examined when detecting the OPL type */
#define RAW_DETECT_MAX_RECORDS        4096

typedef enum {
  RAW_OPL_TYPE_OPL2 = 0,
  RAW_OPL_TYPE_DUAL_OPL2,
  RAW_OPL_TYPE_OPL3
} RAW_OPL_TYPE;

/* =========================================================
 * Data structures
 * ========================================================= */

typedef struct
{
  char     signature[8];
  uint16_t clock;
} RAW_HEADER;

typedef struct 
{
  uint8_t parameter;
  uint8_t command;
} RAW_DATA;

/* =========================================================
 * Player Globals
 * ========================================================= */

 static RAW_HEADER    g_raw_header;
static RAW_OPL_TYPE  g_opl_type;

uint8_t g_segment_list[256];
uint8_t g_segment_index;

RAW_DATA* g_song_data;
uint16_t g_position;

static uint16_t      g_delay_counter;
static uint16_t      g_speed;
static bool          g_second_opl_selected;

/* =========================================================
 * Function declarations
 * ========================================================= */

void next_position(void);

static RAW_OPL_TYPE  raw_detect_opl_type(void);

#endif /* __RAW_H */