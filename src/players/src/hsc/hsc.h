/*
 * HSC: AdLib Composer player implementation for RoboPlay
 */

#ifndef __HSC_H
#define __HSC_H

#include "opl.h"

/* =========================================================
 * Constants
 * ========================================================= */

#define NUMBER_OF_CHANNELS    OPL_2_FM_CHANNELS

#define NUMBER_OF_INSTRUMENTS 128
#define INSTRUMENT_SIZE       12

#define TRACKLIST_SIZE        51
#define PATTERN_LENGTH        64
#define PATTERN_SIZE          (PATTERN_LENGTH * NUMBER_OF_CHANNELS * sizeof(HSC_NOTE))

/* =========================================================
 * Data structures
 * ========================================================= */

 // HSC_NOTE represents a single note/effect pair in a pattern.
typedef struct
{
  uint8_t note;
  uint8_t effect;
} HSC_NOTE;

// HSC_CHANNEL represents the state of a single OPL channel during playback.
typedef struct
{
  uint8_t  instrument;
  int8_t   slide;
  uint16_t frequency;
} HSC_CHANNEL;

// HSC_PATTERN represents a single pattern in the HSC song.
typedef struct
{
  uint8_t   segment;
  HSC_NOTE *data;
} HSC_PATTERN;

/* =========================================================
 * Player Globals
 * ========================================================= */

HSC_CHANNEL g_channels[NUMBER_OF_CHANNELS];
uint8_t     g_instruments[NUMBER_OF_INSTRUMENTS][INSTRUMENT_SIZE];
uint8_t     g_tracklist[TRACKLIST_SIZE];

HSC_PATTERN g_patterns[TRACKLIST_SIZE];

uint8_t g_pattern_position;
uint8_t g_song_position;
bool    g_pattern_break;
bool    g_song_end;
bool    g_6_voice_mode;
uint8_t g_bd;
uint8_t g_fade_in;

uint8_t g_speed;
uint8_t g_delay;

uint8_t g_frequencies[NUMBER_OF_CHANNELS];

/* =========================================================
 * Function declarations
 * ========================================================= */

void handle_event(uint8_t channel, uint8_t note, uint8_t effect);
void play_note(uint8_t channel, uint8_t note);

void set_frequency(uint8_t channel, uint16_t frequency);
void set_volume(uint8_t channel, uint8_t volume_carrier, uint8_t volume_modulator);
void set_instrument(uint8_t channel, uint8_t instrument);

#endif /* __HSC_H */