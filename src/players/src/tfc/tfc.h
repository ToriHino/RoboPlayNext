/*
 * TurboFM Compiled (TFC) player implementation for RoboPlay
 */

#ifndef __TFC_H
#define __TFC_H

#include <stdint.h>

/* =========================================================
 * Constants
 * ========================================================= */

#define NR_OF_CHANNELS 6
#define CHANNEL_SPLIT  3

#define NR_OF_VOICES   8

#define TFC_REG_CHANNEL_BASE 0xa0
#define TFC_REG_CHANNEL_FREQUENCY_MSB 0xa4
#define TFC_REG_CHANNEL_FREQUENCY_END 0xa8
#define TFC_REG_CHANNEL_FEEDBACK 0xb0
#define TFC_REG_CHANNEL_PAN 0xb4
#define TFC_REG_CHANNEL_PAN_1 0xb5
#define TFC_REG_CHANNEL_PAN_2 0xb6
#define TFC_REG_CHANNEL_END 0xb8
#define TFC_PAN_RIGHT_FLAG 0x80

#define GET_UINT8_T     g_data[cursor++]
#define GET_UINT16_T    read_uint16_be(&cursor)

#define LOG2_TABLE 0xC000

enum
{
  /* TFC register numbers interpreted by set_register(). */
  TFC_REG_LFO = 0x22,
  TFC_REG_KEY_ON = 0x28,
  TFC_REG_OPERATOR_BASE = 0x30,
  TFC_REG_OPERATOR_END = 0x90,
  TFC_OPERATOR_GROUP_MASK = 0xfc,
  TFC_OPERATOR_SLOT_MASK = 0x03,
  TFC_CHANNEL_DATA_MASK = 0x3f,
  TFC_PAN_LEFT_FLAG = 0x40,
  TFC_PMS_AMS_SHIFT = 4
};

const uint8_t g_lfo_lut[] =
{
  0, 0, 0, 0, 0, 0, 0, 0, 0xC1, 0xC7, 0xC9, 0xCB, 0xCD, 0xD4, 0xF9, 0xFF
};

const uint16_t g_log2_table[] =
{
      0,   736,  1466,  2190,  2909,  3623,  4331,  5034,
   5732,  6425,  7112,  7795,  8473,  9146,  9814, 10477,
  11136, 11791, 12440, 13086, 13727, 14363, 14996, 15624,
  16248, 16868, 17484, 18096, 18704, 19308, 19909, 20505,
  21098, 21687, 22272, 22854, 23433, 24007, 24579, 25146,
  25711, 26272, 26830, 27384, 27936, 28484, 29029, 29571,
  30109, 30645, 31178, 31707, 32234, 32758, 33279, 33797,
  34312, 34825, 35334, 35841, 36346, 36847, 37346, 37842,
  38336, 38827, 39316, 39802, 40286, 40767, 41246, 41722,
  42196, 42667, 43137, 43603, 44068, 44530, 44990, 45448,
  45904, 46357, 46809, 47258, 47705, 48150, 48593, 49034,
  49472, 49909, 50344, 50776, 51207, 51636, 52063, 52488,
  52911, 53332, 53751, 54169, 54584, 54998, 55410, 55820,
  56229, 56635, 57040, 57443, 57845, 58245, 58643, 59039,
  59434, 59827, 60219, 60609, 60997, 61384, 61769, 62152,
  62534, 62915, 63294, 63671, 64047, 64421, 64794, 65166
};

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
 * Globals
 * ========================================================= */

static TFC_HEADER *g_tfc_header;
static uint8_t    *g_data;

char *g_title;
char *g_author;
char *g_comment;

uint8_t g_channel;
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
void frequency_to_key(uint8_t msb, uint8_t lsb);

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