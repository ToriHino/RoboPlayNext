/*
 * ROL: AdLib Visual Composer music format player for RoboPlay
 */

#ifndef __ROL_H
#define __ROL_H

#include <stdbool.h>
#include <stdint.h>

/* =========================================================
 * Constants
 * ========================================================= */

#define ROL_MAX_VOICES       11
#define ROL_MELODIC_VOICES   9
#define ROL_MAX_TEMPO_EVENTS 64
#define ROL_MAX_INSTRUMENTS  64
#define ROL_MAX_INSTR_EVENTS 16
#define BNK_MAX_NAME_ENTRIES 672 /* STANDARD.BNK entry count, for reference */
#define MAX_SEGMENTS         8

/* ROL header skip sizes */
#define ROL_COMMENT_SIZE      40
#define ROL_UNUSED1_SIZE      1
#define ROL_UNUSED2_SIZE      90
#define ROL_FILLER0_SIZE      38
#define ROL_FILLER1_SIZE      15
#define ROL_FILLER_SIZE       15
#define ROL_INSTR_FILLER_SIZE 3 /* 1 filler + 2 unused after instName */

/* BNK constants */
#define BNK_INS_NAME_SIZE 9
#define BNK_SIG_SIZE      6
#define BNK_RECORD_SIZE   30 /* mode(1)+voicenum(1)+2*SFMOperator(13)+2*waveform(1) */

/* OPL2 register addresses */
#define OPL2_WAVE_CTRL    0x01
#define OPL2_AMMULTI      0x20
#define OPL2_KSLTL        0x40
#define OPL2_ARDR         0x60
#define OPL2_SLRR         0x80
#define OPL2_FREQLO       0xA0
#define OPL2_KEYONFNUM    0xB0
#define OPL2_AMVIB_RHYTHM 0xBD
#define OPL2_FEEDCON      0xC0
#define OPL2_WAVEFORM     0xE0

/* OPL2 masks / values */
#define OPL2_KEYON_MASK      0x20
#define OPL2_RHYTHM_MASK     0x20
#define OPL2_ENABLE_WAVEFORM 0x20
#define OPL2_KSL_MASK        0xC0
#define OPL2_TL_MASK         0x3F
#define OPL2_TL_MIN          0x3F
#define OPL2_FNUMLSB_MASK    0xFF
#define OPL2_FNUMMSB_MASK    0x03
#define OPL2_BLOCK_SHIFT     2

/* Synth constants */
#define ROL_VERSION_MAJOR  0
#define ROL_VERSION_MINOR  4
#define ROL_SILENCE_NOTE   (-12)
#define ROL_MID_PITCH      0x2000u
#define ROL_MAX_VOLUME     0x7F
#define ROL_MAX_TICK_BEAT  60
#define ROL_CARRIER_OFFSET 3
#define ROL_NR_STEP_PITCH  25
#define ROL_MAX_NOTES      96

/* Rhythm-mode channel constants */
#define ROL_BASS_DRUM_CH    6
#define ROL_SNARE_CH        7
#define ROL_TOMTOM_CH       8
#define ROL_TOMTOM_NOTE     24
#define ROL_TOMTOM_TO_SNARE 7
#define ROL_SNARE_NOTE      (ROL_TOMTOM_NOTE + ROL_TOMTOM_TO_SNARE)

/* Collected instrument name: read from segments before BNK file is opened */
#define MAX_COLLECTED_INSTRS (ROL_MAX_VOICES * ROL_MAX_INSTR_EVENTS)

/* g_bnk_names and g_collected_instrs are NOT in static BSS.
 * They use WORKING_BUFFER as load-time scratch. */
#define INSTR_SCRATCH ((CollectedInstr *) WORKING_BUFFER)

/* op_table[9]: melodic voice -> OPL modulator register offset */
static const uint8_t g_op_table[9] = {0x00, 0x01, 0x02, 0x08, 0x09, 0x0A, 0x10, 0x11, 0x12};

/* drum_op_table[4]: rhythm voice (7-10) -> operator register offset
 * indexed by voice - ROL_SNARE_CH */
static const uint8_t g_drum_op_table[4] = {0x14, 0x12, 0x15, 0x11};

/* g_note_octave[96]: OPL block number for each note index */
static const uint8_t g_note_octave[ROL_MAX_NOTES] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7};

/* g_note_index[96]: semitone within octave (0-11) */
static const uint8_t g_note_index[ROL_MAX_NOTES] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};

/* g_fnum_notes[25][12]: F-number table */
static const uint16_t g_fnum_notes[ROL_NR_STEP_PITCH][12] = {
    {343, 364, 385, 408, 433, 459, 486, 515, 546, 579, 614, 650},
    {344, 365, 387, 410, 434, 460, 488, 517, 548, 581, 615, 652},
    {345, 365, 387, 410, 435, 461, 489, 518, 549, 582, 617, 653},
    {346, 366, 388, 411, 436, 462, 490, 519, 550, 583, 618, 655},
    {346, 367, 389, 412, 437, 463, 491, 520, 551, 584, 619, 657},
    {347, 368, 390, 413, 438, 464, 492, 522, 553, 586, 621, 658},
    {348, 369, 391, 415, 439, 466, 493, 523, 554, 587, 622, 660},
    {349, 370, 392, 415, 440, 467, 495, 524, 556, 589, 624, 661},
    {350, 371, 393, 416, 441, 468, 496, 525, 557, 590, 625, 663},
    {351, 372, 394, 417, 442, 469, 497, 527, 558, 592, 627, 665},
    {351, 372, 395, 418, 443, 470, 498, 528, 559, 593, 628, 666},
    {352, 373, 396, 419, 444, 471, 499, 529, 561, 594, 630, 668},
    {353, 374, 397, 420, 445, 472, 500, 530, 562, 596, 631, 669},
    {354, 375, 398, 421, 447, 473, 502, 532, 564, 597, 633, 671},
    {355, 376, 398, 422, 448, 474, 503, 533, 565, 599, 634, 672},
    {356, 377, 399, 423, 449, 475, 504, 534, 566, 600, 636, 674},
    {356, 378, 400, 424, 450, 477, 505, 535, 567, 601, 637, 675},
    {357, 379, 401, 425, 451, 478, 506, 537, 569, 603, 639, 677},
    {358, 379, 402, 426, 452, 479, 507, 538, 570, 604, 640, 679},
    {359, 380, 403, 427, 453, 480, 509, 539, 571, 606, 642, 680},
    {360, 381, 404, 428, 454, 481, 510, 540, 572, 607, 643, 682},
    {360, 382, 405, 429, 455, 482, 511, 541, 574, 608, 645, 683},
    {361, 383, 406, 430, 456, 483, 512, 543, 575, 610, 646, 685},
    {362, 384, 407, 431, 457, 484, 513, 544, 577, 611, 648, 687},
    {363, 385, 408, 432, 458, 485, 514, 545, 578, 612, 649, 688}};

/* =========================================================
 * Data structures
 * ========================================================= */

typedef struct
{
  uint8_t ammulti;  /* reg 0x20 */
  uint8_t ksltl;    /* reg 0x40 */
  uint8_t ardr;     /* reg 0x60 */
  uint8_t slrr;     /* reg 0x80 */
  uint8_t fbc;      /* reg 0xC0 (channel-level) */
  uint8_t waveform; /* reg 0xE0 */
} ROL_OPL2Op;

typedef struct
{
  ROL_OPL2Op mod;
  ROL_OPL2Op car;
} ROL_Instrument;

/* Tempo event: stored in a flat array (small, <=64 events) */
typedef struct
{
  int16_t  tick;
  uint16_t multiplier_q8_8;
} ROL_TempoEvent;

typedef struct
{
  uint8_t  seg;
  uint16_t ofs;
} ROL_PTR;

/* Per-voice playback state.
 * Note/volume/pitch event data lives in mapped segments; we store cursors.
 * Instrument events are pre-resolved at load time into g_instr_events[][]. */
typedef struct
{
  /* Segment cursors -- point to the NEXT unread event in each track */
  ROL_PTR note_ptr;
  ROL_PTR volume_ptr;
  ROL_PTR pitch_ptr;
  ROL_PTR instr_ptr_saved; /* saved at load time for resolve_instruments() */

  /* Remaining event counts */
  uint16_t notes_left;
  uint8_t  instrs_left; /* counts down through g_instr_events[voice][] */
  uint8_t  volumes_left;
  uint8_t  pitches_left;

  /* Note timing state */
  int16_t note_duration;
  int16_t note_elapsed;
  bool    force_note;

  /* End-of-track flags */
  bool note_end;
  bool instr_end;
  bool volume_end;
  bool pitch_end;

  /* Lookahead tick for volume and pitch (read-ahead to avoid re-reading) */
  int16_t next_volume_tick;
  int16_t next_pitch_tick;

  /* OPL state cache */
  uint8_t ksltl_cache;
  uint8_t volume_cache;
  uint8_t kon_oct_fnum;
  int8_t  note_cache;
  bool    key_on_cache;
  int16_t half_tone_offset;
  uint8_t fnum_row;
} ROL_Voice;

/* Instrument event: pre-resolved at load time, indexed during playback */
typedef struct
{
  int16_t tick;
  uint8_t ins_index;
} ROL_InstrEvent;

typedef struct
{
  int16_t tick;
  char    name[BNK_INS_NAME_SIZE];
} CollectedInstr;

static uint8_t g_segment_list[MAX_SEGMENTS];
static uint8_t g_num_segments;
static uint8_t g_current_segment;

/* =========================================================
 * Player globals
 * ========================================================= */

/* ROL header runtime fields */
static uint16_t g_ticks_per_beat;
static uint16_t g_basic_tempo_q8_8;
static uint8_t  g_mode;
static uint8_t  g_num_voices;
static int16_t  g_time_of_last_note;

/* Tempo track (small, stored flat) */
static ROL_TempoEvent g_tempo_events[ROL_MAX_TEMPO_EVENTS];
static uint8_t        g_num_tempo_events;
static uint8_t        g_next_tempo_event;

/* Voice playback state */
static ROL_Voice g_voices[ROL_MAX_VOICES];

/* Resolved instrument table */
static ROL_Instrument g_instruments[ROL_MAX_INSTRUMENTS];
static uint8_t        g_num_instruments;

/* BNK header offsets (read once, used during resolve) */
static int32_t  g_bnk_offset_names;
static int32_t  g_bnk_offset_data;
static uint16_t g_bnk_num_total; /* total entries in name table */
static bool     g_bnk_case_sensitive;

/* Playback state */
static int16_t g_curr_tick;
static bool    g_ended;

/* OPL rhythm state */
static uint8_t g_rhythm_mode;
static uint8_t g_amvib_rhythm_cache;

/* Refresh rate Q8.8 */
static uint16_t g_refresh_q8_8;

/* Filenames */
static char g_bnk_filename[64];
static char g_comment[ROL_COMMENT_SIZE];

/* Instrument event tables (populated at load time, used during playback) */
static ROL_InstrEvent g_instr_events[ROL_MAX_VOICES][ROL_MAX_INSTR_EVENTS];
static uint8_t        g_instr_event_count[ROL_MAX_VOICES];
static uint8_t        g_collected_base[ROL_MAX_VOICES];

/* =========================================================
 * Function declarations
 * ========================================================= */

static bool parse_rol(void);
static void reset_voices(void);
static void set_rhythm_mode(uint8_t mode);
static void update_refresh(uint16_t multiplier_q8_8);
static bool load_file_data(void);
static void collect_instr_names(void);
static bool bnk_load_info(void);
static void resolve_instruments(void);
static void update_voice(uint8_t voice);

#endif /* __ROL_H */