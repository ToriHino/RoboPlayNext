/*
 * RoboPlay for MSX
 * Created by RoboSoft Inc. in 2026
 */

#ifndef __WAVES_H
#define __WAVES_H

#include <stdint.h>
#include <stdbool.h>

/* =========================================================
 * Constants
 * ========================================================= */

#define FRQ_TAB_PC    176
#define FRQ_TAB_AMIGA 177
#define FRQ_TAB_TURBO 178

/* =========================================================
 * Data structures
 * ========================================================= */

// Structure representing a patch part for the YRW801 sound chip
typedef struct
{
    uint8_t   next_patch_note;
    uint8_t   tone_low;
    uint8_t   tone_high;
    uint16_t *frequency_table;
} PATCH_PART;

// Structure representing a patch for the YRW801 sound chip
typedef struct
{
    bool        transpose;
    uint8_t    *header_bytes;
    PATCH_PART  patch_part;
} PATCH;

// Structure representing a GM drum patch for the YRW801 sound chip
typedef struct 
{
    uint8_t   tone;
    uint16_t  frequency;
    uint8_t  *header_bytes;
} GM_DRUM_PATCH;

// Structure representing a custom patch part for the YRW801 sound chip
typedef struct
{
    uint8_t next_patch_note;
    uint8_t tone;
    uint8_t tone_note;
} OWN_PATCH_PART;

// Structure representing a custom patch for the YRW801 sound chip
typedef struct
{
    bool transpose;
    OWN_PATCH_PART patch_part[8];
} OWN_PATCH;

#endif /* __WAVES_H */