/*
 * ADL: Westwood ADL (AdLib) player implementation for RoboPlay
 */

#ifndef __ADL_H
#define __ADL_H

#include <stdbool.h>
#include <stdint.h>

/* =========================================================
 * Constants
 * ========================================================= */

#define ADL_MIN_SIZE           100
#define ADL_MAX_SIZE           65535UL /* up to four 16KB segments */
#define ADL_MAX_CHANNELS       10      /* 0-8 OPL + 9 control */
#define ADL_NUM_VOICES         9
#define ADL_CALLBACKS_PER_SEC  72
#define ADL_PROGRAM_QUEUE_SIZE 16
#define ADL_STOP_PRIORITY      50
#define ADL_MUSIC_MIN_SIZE     400 /* heuristic, see is_music() */

/* Version detection helpers */
#define ADL_VERSION_1 1 /* EoB I          – 150 programs */
#define ADL_VERSION_2 2 /* EoB II         – 250 programs */
#define ADL_VERSION_3 3 /* Dune II / Kyra1 – 250 programs */
#define ADL_VERSION_4 4 /* Kyra2 / LoL    – 500 programs */

// OPL register offset table (operator base for each voice)
static const uint8_t g_reg_offset[ADL_NUM_VOICES] = {0x00, 0x01, 0x02, 0x08, 0x09,
                                                     0x0A, 0x10, 0x11, 0x12};

/* F-Numbers for the 12-tone scale (original Westwood driver) */
static const uint16_t g_freq_table[12] = {0x0134, 0x0147, 0x015A, 0x016F, 0x0184, 0x019C,
                                          0x01B4, 0x01CE, 0x01E9, 0x0207, 0x0225, 0x0246};

/* Pitch-bend tables: rows 0-1 for negative bend, 2-13 for positive (note+2) */
static const uint8_t g_pitch_bend_tables[14][32] = {
    {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x08, 0x09, 0x0A, 0x0B,
     0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16,
     0x17, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x21},
    {0x00, 0x01, 0x02, 0x03, 0x04, 0x06, 0x07, 0x09, 0x0A, 0x0B, 0x0C,
     0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
     0x18, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x22, 0x24},
    {0x00, 0x01, 0x02, 0x03, 0x04, 0x06, 0x08, 0x09, 0x0A, 0x0C, 0x0D,
     0x0E, 0x0F, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x19, 0x1A,
     0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x24, 0x25, 0x26},
    {0x00, 0x01, 0x02, 0x03, 0x04, 0x06, 0x08, 0x0A, 0x0B, 0x0C, 0x0D,
     0x0E, 0x0F, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x1A,
     0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x21, 0x23, 0x25, 0x27, 0x28},
    {0x00, 0x01, 0x02, 0x03, 0x04, 0x06, 0x08, 0x0A, 0x0B, 0x0C, 0x0D,
     0x0E, 0x0F, 0x11, 0x13, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1B, 0x1D,
     0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x28, 0x2A},
    {0x00, 0x01, 0x02, 0x03, 0x05, 0x07, 0x09, 0x0B, 0x0C, 0x0D, 0x0E,
     0x0F, 0x10, 0x11, 0x13, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1B, 0x1D,
     0x1F, 0x20, 0x21, 0x22, 0x23, 0x25, 0x27, 0x29, 0x2B, 0x2D},
    {0x00, 0x01, 0x02, 0x03, 0x05, 0x07, 0x09, 0x0B, 0x0C, 0x0D, 0x0E,
     0x0F, 0x10, 0x11, 0x13, 0x15, 0x16, 0x17, 0x18, 0x1A, 0x1C, 0x1E,
     0x21, 0x24, 0x25, 0x26, 0x27, 0x29, 0x2B, 0x2D, 0x2F, 0x30},
    {0x00, 0x01, 0x02, 0x04, 0x06, 0x08, 0x0A, 0x0C, 0x0D, 0x0E, 0x0F,
     0x10, 0x11, 0x13, 0x15, 0x18, 0x19, 0x1A, 0x1C, 0x1D, 0x1F, 0x21,
     0x23, 0x25, 0x26, 0x27, 0x29, 0x2B, 0x2D, 0x2F, 0x30, 0x32},
    {0x00, 0x01, 0x02, 0x04, 0x06, 0x08, 0x0A, 0x0D, 0x0E, 0x0F, 0x10,
     0x11, 0x12, 0x14, 0x17, 0x1A, 0x19, 0x1A, 0x1C, 0x1E, 0x20, 0x22,
     0x25, 0x28, 0x29, 0x2A, 0x2B, 0x2D, 0x2F, 0x31, 0x33, 0x35},
    {0x00, 0x01, 0x02, 0x04, 0x06, 0x08, 0x0B, 0x0E, 0x0F, 0x10, 0x12,
     0x14, 0x16, 0x18, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x20, 0x22, 0x24,
     0x26, 0x29, 0x2A, 0x2C, 0x2E, 0x30, 0x32, 0x34, 0x36, 0x39},
    {0x00, 0x01, 0x03, 0x05, 0x07, 0x09, 0x0B, 0x0E, 0x0F, 0x10, 0x12,
     0x14, 0x16, 0x19, 0x1B, 0x1E, 0x1F, 0x21, 0x23, 0x25, 0x27, 0x29,
     0x2B, 0x2D, 0x2E, 0x2F, 0x31, 0x32, 0x34, 0x36, 0x39, 0x3C},
    {0x00, 0x01, 0x03, 0x05, 0x07, 0x0A, 0x0C, 0x0F, 0x10, 0x11, 0x13,
     0x15, 0x17, 0x19, 0x1B, 0x1E, 0x1F, 0x20, 0x22, 0x24, 0x26, 0x28,
     0x2B, 0x2E, 0x2F, 0x30, 0x32, 0x34, 0x36, 0x39, 0x3C, 0x3F},
    {0x00, 0x02, 0x04, 0x06, 0x08, 0x0B, 0x0D, 0x10, 0x11, 0x12, 0x14,
     0x16, 0x18, 0x1B, 0x1E, 0x21, 0x22, 0x23, 0x25, 0x27, 0x29, 0x2C,
     0x2F, 0x32, 0x33, 0x34, 0x36, 0x38, 0x3B, 0x3E, 0x41, 0x44},
    {0x00, 0x02, 0x04, 0x06, 0x08, 0x0B, 0x0D, 0x11, 0x12, 0x13, 0x15,
     0x17, 0x1A, 0x1D, 0x20, 0x23, 0x24, 0x25, 0x27, 0x29, 0x2C, 0x2F,
     0x32, 0x35, 0x36, 0x37, 0x39, 0x3B, 0x3E, 0x41, 0x44, 0x47}};

/* =========================================================
 * Data structures
 * ========================================================= */

typedef struct
{
  bool     lock;
  bool     repeating;
  uint8_t  opExtraLevel2;
  uint16_t dataptr; /* offset into the sound data, 0 = none */
  uint8_t  duration;
  uint8_t  repeatCounter;
  int8_t   baseOctave;
  uint8_t  priority;
  uint8_t  dataptrStackPos;
  uint16_t dataptrStack[4];
  int8_t   baseNote;
  uint8_t  slideTempo;
  uint8_t  slideTimer;
  int16_t  slideStep;
  int16_t  vibratoStep;
  uint8_t  vibratoStepRange;
  uint8_t  vibratoStepsCountdown;
  uint8_t  vibratoNumSteps;
  uint8_t  vibratoDelay;
  uint8_t  vibratoTempo;
  uint8_t  vibratoTimer;
  uint8_t  vibratoDelayCountdown;
  uint8_t  opExtraLevel1;
  uint8_t  spacing2;
  uint8_t  baseFreq;
  uint8_t  tempo;
  uint8_t  timer;
  uint8_t  regAx;
  uint8_t  regBx;
  /* Effect IDs (original used function pointers) */
  uint8_t  primaryEffect;   /* 0 = none, 1 = slide, 2 = vibrato */
  uint8_t  secondaryEffect; /* 0 = none, 1 = secondaryEffect1 */
  uint8_t  fractionalSpacing;
  uint8_t  opLevel1;
  uint8_t  opLevel2;
  uint8_t  opExtraLevel3;
  uint8_t  twoChan;
  uint8_t  unk39;
  uint8_t  unk40;
  uint8_t  spacing1;
  uint8_t  durationRandomness;
  uint8_t  secondaryEffectTempo;
  uint8_t  secondaryEffectTimer;
  int8_t   secondaryEffectSize;
  int8_t   secondaryEffectPos;
  uint8_t  secondaryEffectRegbase;
  uint16_t secondaryEffectData;
  uint8_t  tempoReset;
  uint8_t  rawNote;
  int8_t   pitchBend;
  uint8_t  volumeModifier;
} ADL_CHANNEL;

typedef struct
{
  uint16_t data; /* offset into the sound data, 0 = none */
  uint8_t  id;
  uint8_t  volume;
} ADL_QUEUE_ENTRY;

/* =========================================================
 * Player Globals
 * ========================================================= */

static ADL_CHANNEL     g_channels[ADL_MAX_CHANNELS];
static ADL_QUEUE_ENTRY g_program_queue[ADL_PROGRAM_QUEUE_SIZE];

static uint8_t  g_raw_segments[8]; /* enough for ~128 KB */
static uint8_t  g_out_segments[8];
static uint8_t  g_out_segment_count;
static uint8_t *g_song_segments;
static uint8_t  g_current_segment;
static bool     g_segment_valid;

static uint16_t g_data_start; /* file position of the sound data */
static uint16_t g_sound_data_size;
static uint32_t g_file_size;

static uint8_t g_version;
static int     g_num_programs;
static int     g_num_subsongs;
static int     g_cur_subsong;

static uint8_t g_track_entries[500]; /* enough for v4 */

static uint8_t g_subsong_map[250]; /* player subsong -> file entry */
static uint8_t g_playable_count;
static uint8_t g_default_index;
static char    g_description[48];

static int  g_program_queue_start;
static int  g_program_queue_end;
static int  g_program_start_timeout;
static bool g_retry_sounds;

static uint8_t g_cur_channel;
static uint8_t g_cur_reg_offset;
static uint8_t g_tempo;
static uint8_t g_callback_timer;
static uint8_t g_beat_divider;
static uint8_t g_beat_div_cnt;
static uint8_t g_beat_counter;
static uint8_t g_beat_waiting;
static uint8_t g_rhythm_section_bits;
static uint8_t g_vibrato_and_am_depth_bits;

static uint8_t g_music_volume;
static uint8_t g_sfx_volume;

static uint16_t g_rnd;
static uint16_t g_sync_jump_mask;

static bool g_song_end;
static bool g_song_playing;

/* Rhythm operator levels (kept for completeness) */
static uint8_t g_op_level_bd, g_op_level_hh, g_op_level_sd;
static uint8_t g_op_level_tt, g_op_level_cy;
static uint8_t g_op_extra_level1_hh, g_op_extra_level2_hh;
static uint8_t g_op_extra_level1_cy, g_op_extra_level2_cy;
static uint8_t g_op_extra_level1_tt, g_op_extra_level2_tt;
static uint8_t g_op_extra_level1_sd, g_op_extra_level2_sd;
static uint8_t g_op_extra_level1_bd, g_op_extra_level2_bd;

/* =========================================================
 * Function declarations
 * ========================================================= */

static void     build_subsong_map(void);
static void     build_description(void);
static uint16_t get_track_entry(const uint16_t subsong);

/* File / memory helpers */
static bool     read_file(const char *const file_name);
static void     select_segment(const uint8_t segment);
static uint8_t  peek(const uint8_t *segments, const uint16_t pos);
static uint16_t peek_word(const uint8_t *segments, const uint16_t pos);

/* Sound data access by offset */
static uint8_t  data_byte(uint16_t pos);
static uint16_t data_word(uint16_t pos);
static bool     has_bytes(uint16_t pos, uint8_t count);
static uint16_t offset_by(uint16_t pos, int16_t add);

/* Driver core (stubs for now) */
static void reset_adlib_state(void);
static void write_opl(const uint8_t reg, const uint8_t value);
static void init_channel(ADL_CHANNEL *channel);
static void note_off(ADL_CHANNEL *channel);
static void init_adlib_channel(const uint8_t num);
static void setup_programs(void);
static void execute_programs(void);
static void callback(void);

static uint16_t get_program(const int prog_id);
static uint16_t get_instrument(const int instrument_id);

static void start_sound(const int track, const int volume);
static void stop_all_channels(void);

#endif /* __ADL_H */