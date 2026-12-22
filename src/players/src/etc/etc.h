/*
 * ETC: Sam Coupe E-Tracker compiled player implementation for RoboPlay
 */

#ifndef __ETC_H
#define __ETC_H

#include <stdint.h>
#include <stdbool.h>
#include "saa1099.h"

/* =========================================================
 * Constants
 * ========================================================= */

#define NR_OF_CHANNELS     SAA1099_NUMBER_OF_CHANNELS
#define DEFAULT_TUNE_DELAY 6

#define TONES_PER_OCTAVE 12

#define NR_OF_REGISTERS (SAA1099_ENVELOPE_GENERATOR_1 + 1)

// ETC header and optional included-player prefix.
#define ETC_SIGNATURE_LENGTH         0x14
#define ETC_INCLUDED_PLAYER_SIZE     0x4b3
#define ETC_VOLUME_TABLE_MARKER_SIZE 1
#define ETC_REFRESH_RATE_HZ          50.0f

// ETC channel packing into SAA1099 register fields.
#define ETC_CHANNELS_PER_PATTERN  3
#define ETC_REGISTER_ENABLE_SHIFT 1

// Song-position and stream control bytes.
#define ETC_SONG_LOOP_MARKER             0xff
#define ETC_SONG_LOOP_POSITION_MARKER    0xfe
#define ETC_SONG_TRANSPOSE_COMMAND       0x60
#define ETC_INSTRUMENT_LOOP_START_MARKER 0xfe
#define ETC_INSTRUMENT_LOOP_MARKER       0xfc
#define ETC_ORNAMENT_LOOP_START_MARKER   0xfe
#define ETC_ORNAMENT_LOOP_MARKER         0xff
#define ETC_NOTE_SILENCE                 0x5f
#define ETC_NOTE_VALUE_WRAP              0x100
#define ETC_NOTE_TRANSPOSE_WRAP          0x60
#define ETC_TONE_PERIOD_MASK             0x07ff
#define ETC_TONE_FREQUENCY_MASK          0xff

// Encoded instrument and ornament fields.
#define ETC_INSTRUMENT_DELAY_FLAG           0x01
#define ETC_INSTRUMENT_DELAY_SHIFT          1
#define ETC_INSTRUMENT_DELAY_BASE           2
#define ETC_INSTRUMENT_TONE_ENABLE          0x10
#define ETC_INSTRUMENT_NOISE_ENABLE         0x20
#define ETC_INSTRUMENT_NOISE_SHIFT          6
#define ETC_INSTRUMENT_NOISE_GROUP_SHIFT    4
#define ETC_INSTRUMENT_TONE_DEVIATION_MASK  0x0e
#define ETC_INSTRUMENT_TONE_DEVIATION_SHIFT 1
#define ETC_INSTRUMENT_OCTAVE_SHIFT         8
#define ETC_ORNAMENT_CONTROL_OCTAVES        8
#define ETC_ORNAMENT_CONTROL_THRESHOLD      (ETC_ORNAMENT_CONTROL_OCTAVES * TONES_PER_OCTAVE)

// Packed left/right amplitude fields.
#define ETC_VOLUME_RIGHT_SHIFT 4
#define ETC_VOLUME_LEFT_SHIFT  4

// ETC command bytes
#define DELAY_NEXT_NOTE      0xd2
#define SET_NOTE             0x72
#define SET_INSTRUMENT       0x52
#define END_OF_TRACK         0x51
#define STOP_SOUND           0x50
#define SET_ORNAMENT         0x30
#define INSTRUMENT_INVERSION 0x2e
#define ENVELOPE             0x21
#define VOLUME_REDUCTION     0x11
#define EXTENDED_NOISE       0x0f
#define TUNE_DELAY           0x00

// Lookup table for the 12-tone equal-tempered scale, with each entry representing the frequency of
// a note in the scale. The table is indexed by the note's position in the scale, with 0
// representing the first note (C) and 11 representing the last note (B).
static const uint8_t g_envelopes[] = {
    SAA1099_ENVELOPE_LEFT_RIGHT_SAME | SAA1099_ENVELOPE_BITS_4 | SAA1099_ENVELOPE_MODE_ZERO |
        SAA1099_ENVELOPE_RESET,

    SAA1099_ENVELOPE_LEFT_RIGHT_SAME | SAA1099_ENVELOPE_BITS_3 |
        SAA1099_ENVELOPE_MODE_REPEAT_DECAY | SAA1099_ENVELOPE_ENABLED,
    SAA1099_ENVELOPE_LEFT_RIGHT_SAME | SAA1099_ENVELOPE_BITS_3 |
        SAA1099_ENVELOPE_MODE_REPEAT_ATTACK | SAA1099_ENVELOPE_ENABLED,
    SAA1099_ENVELOPE_LEFT_RIGHT_SAME | SAA1099_ENVELOPE_BITS_3 |
        SAA1099_ENVELOPE_MODE_REPEAT_TRIANGLE | SAA1099_ENVELOPE_ENABLED,

    SAA1099_ENVELOPE_LEFT_RIGHT_SAME | SAA1099_ENVELOPE_BITS_4 |
        SAA1099_ENVELOPE_MODE_REPEAT_DECAY | SAA1099_ENVELOPE_ENABLED,
    SAA1099_ENVELOPE_LEFT_RIGHT_SAME | SAA1099_ENVELOPE_BITS_4 |
        SAA1099_ENVELOPE_MODE_REPEAT_ATTACK | SAA1099_ENVELOPE_ENABLED,
    SAA1099_ENVELOPE_LEFT_RIGHT_SAME | SAA1099_ENVELOPE_BITS_4 |
        SAA1099_ENVELOPE_MODE_REPEAT_TRIANGLE | SAA1099_ENVELOPE_ENABLED,

    SAA1099_ENVELOPE_LEFT_RIGHT_INVERSE | SAA1099_ENVELOPE_BITS_3 |
        SAA1099_ENVELOPE_MODE_REPEAT_DECAY | SAA1099_ENVELOPE_ENABLED,
    SAA1099_ENVELOPE_LEFT_RIGHT_INVERSE | SAA1099_ENVELOPE_BITS_3 |
        SAA1099_ENVELOPE_MODE_REPEAT_ATTACK | SAA1099_ENVELOPE_ENABLED,
    SAA1099_ENVELOPE_LEFT_RIGHT_INVERSE | SAA1099_ENVELOPE_BITS_3 |
        SAA1099_ENVELOPE_MODE_REPEAT_TRIANGLE | SAA1099_ENVELOPE_ENABLED,

    SAA1099_ENVELOPE_LEFT_RIGHT_INVERSE | SAA1099_ENVELOPE_BITS_4 |
        SAA1099_ENVELOPE_MODE_REPEAT_DECAY | SAA1099_ENVELOPE_ENABLED,
    SAA1099_ENVELOPE_LEFT_RIGHT_INVERSE | SAA1099_ENVELOPE_BITS_4 |
        SAA1099_ENVELOPE_MODE_REPEAT_ATTACK | SAA1099_ENVELOPE_ENABLED,
    SAA1099_ENVELOPE_LEFT_RIGHT_INVERSE | SAA1099_ENVELOPE_BITS_4 |
        SAA1099_ENVELOPE_MODE_REPEAT_TRIANGLE | SAA1099_ENVELOPE_ENABLED,
};

// Lookup table for division-by-12 operations on 8-bit values. The value at index i is equal to i
// / 12.
static const uint8_t g_div12[256] = {
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,
    2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,
    4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  5,  5,  5,  5,  5,  5,  5,  5,  5,  5,  5,  5,
    6,  6,  6,  6,  6,  6,  6,  6,  6,  6,  6,  6,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,
    8,  8,  8,  8,  8,  8,  8,  8,  8,  8,  8,  8,  9,  9,  9,  9,  9,  9,  9,  9,  9,  9,  9,  9,
    10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
    12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13,
    14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17,
    18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 18, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19,
    20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 21, 21, 21, 21};

// Lookup table for modulo-12 and division-by-12 operations on 8-bit values.
static const uint8_t g_mod12[256] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3};

// Lookup table for the 12-tone equal-tempered scale, with each entry representing the frequency of
// a note in the scale.
static const uint8_t g_note_frequencies[] = {
    0x05, /* C  */
    0x21, /* C# */
    0x3c, /* D  */
    0x55, /* D# */
    0x6d, /* E  */
    0x84, /* F  */
    0x99, /* F# */
    0xad, /* G  */
    0xc0, /* G# */
    0xd2, /* A  */
    0xe3, /* A# */
    0xf3  /* B  */
};

// Instrument and ornament "none" definitions, used to represent the absence of an instrument or
// ornament in a channel.
static const uint8_t g_instrument_none[] = {
    0xfe,                  /* set loop */
    0x01, 0x00, 0x00, 0xfc /* get loop*/
};

// Ornament "none" definition, used to represent the absence of an ornament in a channel.
static const uint8_t g_ornament_none[] = {
    0xfe,      /* set loop */
    0x00, 0xff /* get loop*/
};

/* =========================================================
 * Data structures
 * ========================================================= */

// Structure representing the header of an E-Tracker file
typedef struct
{
  uint16_t positions_offset;
  uint16_t patterns_offset;
  uint16_t samples_offset;
  uint16_t ornaments_offset;
  uint16_t samples_volume_decode_table;
  uint8_t  signature[ETC_SIGNATURE_LENGTH];
} ETC_HEADER;

// Structure representing a channel in the E-Tracker player
typedef struct
{
  uint8_t *track;
  uint8_t *instrument;
  uint8_t *instrument_loop;
  uint8_t *ornament;
  uint8_t *ornament_loop;

  uint8_t  note;
  uint8_t  ornament_note;
  uint16_t tone_deviation;

  uint8_t amplitude;
  uint8_t tone_frequency;
  uint8_t octave;

  bool frequency_enable;
  bool noise_enable;

  uint8_t *instrument_start;
  uint8_t *ornament_start;

  uint8_t delay_next_note;
  uint8_t delay_next_ornament;
  uint8_t delay_next_instrument;
  uint8_t delay_next_volume;

  bool    instrument_inversion;
  uint8_t volume_reduction;
} ETC_CHANNEL_DATA;

// Structure representing a volume table entry in an E-Tracker file
typedef struct
{
  uint8_t code;
  uint8_t delay;
} ETC_VOLUME_TABLE_ENTRY;

/* =========================================================
 * Player Globals
 * ========================================================= */

uint8_t    *g_file_data;
ETC_HEADER *g_header;

static uint8_t g_value;

uint16_t *g_patterns;
uint16_t *g_samples;
uint16_t *g_ornaments;

uint8_t                 g_default_volume_marker;
ETC_VOLUME_TABLE_ENTRY *g_volume_table;

uint8_t *g_song_position;
uint8_t *g_loop_position;
uint8_t  g_transposition;

uint8_t g_delay;
uint8_t g_tune_delay;

uint8_t g_envelope_generator_0;
uint8_t g_envelope_generator_1;

uint8_t g_noise_0;
uint8_t g_noise_1;

uint8_t g_extended_noise_0;
uint8_t g_extended_noise_1;

ETC_CHANNEL_DATA  g_channel_data[NR_OF_CHANNELS];
ETC_CHANNEL_DATA *g_current_channel_data;
uint8_t           g_current_channel;

uint8_t g_out_values[NR_OF_REGISTERS];

/* =========================================================
 * Function declarations
 * ========================================================= */

void set_instrument(uint8_t channel, uint8_t *instrument);
void set_ornament(uint8_t channel, uint8_t *ornament);

void update_song_position(void);

void update_channel(uint8_t channel);
void handle_instrument(void);
void handle_ornament(void);
void handle_volume(void);

bool get_note(uint8_t channel);

void cmd_set_delay_next_note(uint8_t channel, uint8_t delay);
void cmd_set_note(uint8_t channel, uint8_t note);
void cmd_set_instrument(uint8_t channel, uint8_t instrument_index);
void cmd_end_of_track(void);
void cmd_stop_sound(uint8_t channel);
void cmd_set_ornament(uint8_t channel, uint8_t ornament_index);
void cmd_instrument_inversion(uint8_t channel, uint8_t inversion);
void cmd_envelope(uint8_t channel, uint8_t envelope);
void cmd_volume_reduction(uint8_t channel, uint8_t reduction);
void cmd_extended_noise(uint8_t channel, uint8_t extended_noise);
void cmd_tune_delay(uint8_t delay);

#endif /* __ETC_H */