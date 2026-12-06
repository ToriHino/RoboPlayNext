/*
 * S98: S98 (v0-v3) register log player implementation for RoboPlay
 */
 
#ifndef __S98_H
#define __S98_H
 
#include <stdint.h>
#include <stdbool.h>
 
/* =========================================================
 * Constants
 * ========================================================= */
 
#define S98_HEADER_ID    "S98"      /* first 3 bytes of the header, 4th is the version char */
#define S98_VERSION_0    '0'
#define S98_VERSION_3    '3'
#define S98_MAX_DEVICES  16
 
#define CMD_SYNC         0xFF       /* wait 1 tick */
#define CMD_NSYNC        0xFE       /* wait <n+2> ticks, n is a variable length number */
#define CMD_END          0xFD       /* end of data / jump to loop offset */
 
/* S98 v3 device types */
#define S98_DEV_NONE     0
#define S98_DEV_PSG      1
#define S98_DEV_OPN      2
#define S98_DEV_OPN2     3
#define S98_DEV_OPNA     4
#define S98_DEV_OPM      5
#define S98_DEV_OPLL     6
#define S98_DEV_OPL      7
#define S98_DEV_OPL2     8
#define S98_DEV_OPL3     9
#define S98_DEV_DCSG     15
 
/* Where a device's writes are routed to */
#define S98_TARGET_NONE  0
#define S98_TARGET_PSG_1 1
#define S98_TARGET_PSG_2 2
#define S98_TARGET_OPM   3
#define S98_TARGET_OPLL  4
#define S98_TARGET_OPL_1 5          /* first OPL/OPL2 chip  -> OPL_1_WRITE */
#define S98_TARGET_OPL_2 6          /* second OPL/OPL2 chip -> OPL_2_WRITE */
#define S98_TARGET_OPL3  7          /* OPL3: port 0 -> OPL_1_WRITE, port 1 -> OPL_2_WRITE */
#define S98_TARGET_OPNA  8          /* OPN/OPNA: port -> OPNA bank (SSG is in bank 0) */

#ifndef OPNA_WRITE
#define OPNA_WRITE(bank, reg, val) g_player_interface->write_opna_register((bank), (reg), (val))
#endif
 
#define S98_TAG_SIZE     256
#define S98_TEXT_SIZE    40
 
/* =========================================================
 * Data structures
 * ========================================================= */
 
typedef struct
{
    uint8_t  magic[4];              /* "S98" + version char */
    uint32_t timerNumerator;        /* default 10 */
    uint32_t timerDenominator;      /* default 1000 */
    uint32_t compress;              /* must be 0 */
    uint32_t tagOffset;             /* 0 = no tag */
    uint32_t dumpOffset;            /* start of the command stream */
    uint32_t loopOffset;            /* 0 = no loop */
    uint32_t deviceCount;           /* 0 = single OPNA */
} S98_HEADER;
 
typedef struct
{
    uint32_t type;
    uint32_t clock;
    uint32_t pan;
    uint32_t reserved;
} S98_DEVICE;
 
/* =========================================================
 * Player Globals
 * ========================================================= */
 
S98_HEADER g_s98_header;
 
uint8_t  g_segment_list[256];
uint8_t  g_segment_count;
uint8_t  g_segment_index;
 
uint32_t g_index_pointer;           /* index into the command stream (0 = dump offset) */
uint32_t g_s98_size;                /* size of the command stream in bytes */
uint32_t g_loop_index;              /* loop position in the stream, valid if g_has_loop */
bool     g_has_loop;
bool     g_loop_guard;              /* set after a loop jump, cleared by a sync */
 
uint32_t g_wait_ticks;
 
uint8_t  g_device_target[S98_MAX_DEVICES];
uint8_t  g_device_count;
uint8_t  g_opl_count;               /* 0, 1 or 2 (2 also for OPL3) */
bool     g_has_opl3;
uint8_t  g_psg_count;               /* 0, 1 or 2 */
bool     g_has_opm;
bool     g_has_opll;
 
float    g_refresh_rate;            /* ticks per second = denominator / numerator */
 
char     g_description[64];
char     g_title[S98_TEXT_SIZE];
char     g_author[S98_TEXT_SIZE];
 
uint8_t* g_song_data;
 
/* =========================================================
 * Function declarations
 * ========================================================= */
 
uint8_t  get_s98_data(void);
 
#endif /* __S98_H */