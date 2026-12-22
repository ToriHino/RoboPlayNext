/*
 * TFC: TurboFM Compiled player implementation for RoboPlay
 */

#ifndef __TFC_H
#define __TFC_H

#include <stdint.h>

/* =========================================================
 * Constants
 * ========================================================= */

#define NR_OF_CHANNELS 6
#define CHANNEL_SPLIT  3

#define NR_OF_VOICES 8

#define TFC_REG_CHANNEL_BASE          0xa0
#define TFC_REG_CHANNEL_FREQUENCY_MSB 0xa4
#define TFC_REG_CHANNEL_FREQUENCY_END 0xa8
#define TFC_REG_CHANNEL_FEEDBACK      0xb0
#define TFC_REG_CHANNEL_PAN           0xb4
#define TFC_REG_CHANNEL_PAN_1         0xb5
#define TFC_REG_CHANNEL_PAN_2         0xb6
#define TFC_REG_CHANNEL_END           0xb8
#define TFC_PAN_RIGHT_FLAG            0x80

#define GET_UINT8_T  g_data[cursor++]
#define GET_UINT16_T read_uint16_be(&cursor)

enum
{
  /* TFC register numbers interpreted by set_register(). */
  TFC_REG_LFO             = 0x22,
  TFC_REG_KEY_ON          = 0x28,
  TFC_REG_OPERATOR_BASE   = 0x30,
  TFC_REG_OPERATOR_END    = 0x90,
  TFC_OPERATOR_GROUP_MASK = 0xfc,
  TFC_OPERATOR_SLOT_MASK  = 0x03,
  TFC_CHANNEL_DATA_MASK   = 0x3f,
  TFC_PAN_LEFT_FLAG       = 0x40,
  TFC_PMS_AMS_SHIFT       = 4
};

const uint8_t g_lfo_lut[] = {0,    0,    0,    0,    0,    0,    0,    0,
                             0xC1, 0xC7, 0xC9, 0xCB, 0xCD, 0xD4, 0xF9, 0xFF};

/* =========================================================
 * Data structures
 * ========================================================= */

// Structure representing the header of a TFC file
typedef struct
{
  uint8_t  signature[6];
  uint8_t  version[3];
  uint8_t  frequency;
  uint16_t offsets[NR_OF_CHANNELS];
  uint8_t  reserved[12];
} TFC_HEADER;

/* =========================================================
 * Player Globals
 * ========================================================= */

static TFC_HEADER *g_tfc_header;
static uint8_t    *g_data;

char *g_title;
char *g_author;
char *g_comment;

uint8_t  g_channel;
uint16_t g_cursor[NR_OF_CHANNELS];

uint8_t  g_repeat_frames[NR_OF_CHANNELS];
uint16_t g_return_address[NR_OF_CHANNELS];

uint16_t g_loop[NR_OF_CHANNELS];

uint8_t g_frequency_msb[NR_OF_VOICES];
uint8_t g_rl_fb_connect[NR_OF_VOICES];

uint16_t g_frequency[NR_OF_CHANNELS];
uint8_t  g_skip[NR_OF_CHANNELS];

uint8_t g_channel_offset;

/* =========================================================
 * Function declarations
 * ========================================================= */

void set_register(uint8_t reg, uint8_t val);

void write_slots(uint8_t reg, uint8_t val);
void write_channels(uint8_t reg, uint8_t val);

uint16_t parse_frame_control(uint16_t cursor);
uint16_t parse_frame_commands(uint16_t cursor);
uint16_t parse_frame_data(uint16_t cursor);

void set_slide(uint8_t slide);
void set_frequency(uint16_t frequency);
void set_key_off(void);
void set_key_on(void);

#endif /* __TFC_H */