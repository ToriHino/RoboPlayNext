/*
 * MID: Standard MIDI file player for external interfaces implementation for RoboPlay
 */

#ifndef __MID_EXT_H
#define __MID_EXT_H

#include <stdint.h>
#include <stdbool.h>

/* =========================================================
 * Constants
 * ========================================================= */

#define MIDI_HEADER_SIZE 14
#define MAX_NR_OF_TRACKS 64

/* Replay rate in Hz. Must be >= 60: the 32-bit tempo math in get_refresh_rate()
   is sized for that. Higher rates (e.g. 120 or 200) reduce event jitter on an
   external synth, provided the framework can call update() that often. */
#define REPLAY_RATE_HZ 60

/* 1000000 / REPLAY_RATE_HZ in 24.8 fixed point (4266667 at 60 Hz) */
#define STEP_BASE ((1000000UL * 256UL + REPLAY_RATE_HZ / 2) / REPLAY_RATE_HZ)

/* End of the data window of a mapper segment */
#define SEGMENT_END ((uint8_t *) (SONG_BASE_ADDRESS + SONG_DATA_SIZE))

/* Macros for efficient big-endian word reading on Z80 */
#define BE_WORD(ptr) (((uint16_t) ((uint8_t *) (ptr))[0] << 8) | ((uint8_t *) (ptr))[1])
#define BE_DWORD(ptr)                                                                              \
  (((uint32_t) ((uint8_t *) (ptr))[0] << 24) | ((uint32_t) ((uint8_t *) (ptr))[1] << 16) |         \
   ((uint32_t) ((uint8_t *) (ptr))[2] << 8) | ((uint8_t *) (ptr))[3])

/* True when the cached read position (g_seg / g_ptr) has reached or passed the end of track t */
#define TRACK_AT_END(t)                                                                            \
  (g_seg > (t)->end_segment || (g_seg == (t)->end_segment && g_ptr >= (t)->end_track_data))

/* =========================================================
 * Data structures
 * ========================================================= */

typedef struct
{
  uint8_t  file_format;
  uint8_t  number_of_tracks;
  uint16_t ticks_per_qnote;
} MIDI_HEADER;

typedef struct
{
  bool     track_finished;
  uint32_t waiting_for;

  uint8_t last_command;

  uint8_t  start_segment;
  uint8_t *start_track_data;
  uint8_t  segment;
  uint8_t *track_data;

  /* First position after the last byte of the track */
  uint8_t  end_segment;
  uint8_t *end_track_data;
} TRACK_DATA;

/* =========================================================
 * Player Globals (defined in mid_ext.c)
 * ========================================================= */

extern MIDI_HEADER g_header;
extern TRACK_DATA  g_track_data[MAX_NR_OF_TRACKS];

/* Cached read position of the track being processed */
extern TRACK_DATA *g_cur_track;
extern uint8_t    *g_ptr;
extern uint8_t     g_seg;

/* Fractional part (1/256 tick) of the ticks per update, and its accumulator */
extern uint8_t g_ticks_fraction_step;
extern uint8_t g_ticks_fraction;

extern uint32_t g_qnote_duration;

extern uint16_t g_ticks_per_update;
extern uint32_t g_MIDI_counter;

extern uint8_t g_ended;

/* =========================================================
 * Function declarations
 * ========================================================= */

bool load_track_data(void);

uint8_t  read_byte(void);
void     next_segment(void);
void     skip_bytes(uint32_t count);
uint32_t get_variable_len(void);
void     get_delta_time(void);

void change_speed(uint32_t speed);
void midi_silence_all(void);

void handle_track_event(void);
void handle_meta_event(uint8_t sub_type);
void handle_sys_ex_event(uint8_t status, uint8_t first_length_byte);

#endif /* __MID_EXT_H */
