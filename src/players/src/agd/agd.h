/*
 * AGD: HERAD (Herbulot AdLib System) player implementation for RoboPlay
 */

#ifndef __AGD_H
#define __AGD_H

#include <stdbool.h>
#include <stdint.h>

/* =========================================================
 * Constants
 * ========================================================= */

#define HERAD_MIN_SIZE     6
#define HERAD_MAX_SIZE     75775UL
#define HERAD_HEAD_SIZE    52
#define HERAD_MAX_TRACKS   21
#define HERAD_MAX_CHANNELS 18
#define HERAD_NUM_VOICES   9
#define HERAD_NUM_NOTES    12
#define HERAD_INST_SIZE    40
#define HERAD_BEND_CENTER  0x40

#define HERAD_NOTE_OFF    0
#define HERAD_NOTE_ON     1
#define HERAD_NOTE_UPDATE 2

#define HERAD_COMP_NONE 0
#define HERAD_COMP_HSQ  1
#define HERAD_COMP_SQX  2

#define HERAD_RAW_SEGMENTS 5
#define HERAD_OUT_SEGMENTS 4

static const uint8_t  g_slot_offset[HERAD_NUM_VOICES]  = {0, 1, 2, 8, 9, 10, 16, 17, 18};
static const uint16_t g_fnum[HERAD_NUM_NOTES]          = {343, 364, 385, 408, 433, 459,
                                                          486, 515, 546, 579, 614, 650};
static const uint8_t  g_fine_bend[HERAD_NUM_NOTES + 1] = {19, 21, 21, 23, 25, 26, 27,
                                                          29, 31, 33, 35, 36, 37};
static const uint8_t  g_coarse_bend[10]                = {0, 5, 10, 15, 20, 0, 6, 12, 18, 24};

/* =========================================================
 * Data structures
 * ========================================================= */

typedef struct
{
  int8_t  mode; /* -1 = keymap (version 2) */
  uint8_t voice;
  uint8_t mod_ksl, mod_mul, feedback, mod_A, mod_S, mod_eg, mod_D, mod_R;
  uint8_t mod_out, mod_am, mod_vib, mod_ksr, con;
  uint8_t car_ksl, car_mul, pan, car_A, car_S, car_eg, car_D, car_R;
  uint8_t car_out, car_am, car_vib, car_ksr;
  int8_t  mc_fb_at;
  uint8_t mod_wave, car_wave;
  int8_t  mc_mod_out_vel, mc_car_out_vel, mc_fb_vel;
  uint8_t mc_slide_coarse, mc_transpose, mc_slide_dur;
  int8_t  mc_slide_range;
  uint8_t dummy;
  int8_t  mc_mod_out_at, mc_car_out_at;
} HERAD_INSTRUMENT;

typedef struct
{
  uint16_t start;
  uint16_t end;
  uint16_t pos;
  uint16_t counter;
  uint16_t ticks;
} HERAD_TRACK;

typedef struct
{
  uint8_t program;
  uint8_t note;
  bool    keyon;
  uint8_t bend;
  uint8_t slide_dur;
} HERAD_CHANNEL;

/* =========================================================
 * Player Globals
 * ========================================================= */

static HERAD_TRACK   g_track[HERAD_MAX_CHANNELS];
static HERAD_CHANNEL g_channel[HERAD_MAX_CHANNELS];
/* Copy of the instrument playing on each channel, so update() does not need
   to switch segments to get at instrument parameters */
static HERAD_INSTRUMENT g_voice_inst[HERAD_MAX_CHANNELS];

static uint8_t  g_raw_segments[HERAD_RAW_SEGMENTS];
static uint8_t  g_out_segments[HERAD_OUT_SEGMENTS];
static uint8_t  g_out_segment_count;
static uint8_t *g_song_segments;
static uint8_t  g_inst_segment;
static uint8_t  g_current_segment;
static bool     g_segment_valid;

static uint32_t g_file_size;

/* Decompression state */
static uint16_t g_src_pos;
static uint16_t g_src_end;
static uint16_t g_dst_pos;
static uint16_t g_queue;
static uint8_t  g_queue_bits;
static bool     g_unpack_error;

static uint8_t  g_compression;
static bool     g_agd;
static bool     g_v2;
static uint8_t  g_number_of_tracks;
static uint8_t  g_number_of_insts;
static uint16_t g_speed;
static uint16_t g_timer;
static bool     g_song_end;

/* =========================================================
 * Function declarations
 * ========================================================= */

static bool     read_file(const char *const file_name);
static bool     unpack(void);
static uint16_t peek_word(const uint8_t *segments, const uint16_t pos);
static void     select_segment(const uint8_t segment);
static bool     detect_v2(void);
static void     process_events(void);
static void     load_instrument(const uint8_t c, const uint8_t index);

#endif /* __AGD_H */