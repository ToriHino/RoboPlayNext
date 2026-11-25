/*
 * MID: Standard MIDI file player for external interfaces implementation for RoboPlay
 */
 
#include "player_interface.h"
#include "mid_ext.h"
 
/* =========================================================
 * Player globals
 * ========================================================= */
 
MIDI_HEADER g_header;
TRACK_DATA  g_track_data[MAX_NR_OF_TRACKS];
 
TRACK_DATA *g_cur_track;
uint8_t    *g_ptr;
uint8_t     g_seg;
 
uint8_t g_ticks_fraction_step;
uint8_t g_ticks_fraction;
 
uint32_t g_qnote_duration;
 
uint16_t g_ticks_per_update;
uint32_t g_MIDI_counter;
 
uint8_t  g_ended;
 
/* =========================================================
 * RoboPlay player interface
 * ========================================================= */
 
/* =========================================================
 * Player interface: get_player_info
 *
 * Return a short string identifying this player implementation.
 * ========================================================= */
const char* get_player_info(void)
{
  return "Standard MIDI file player (External device) V1.3 by RoboSoft";
}
 
/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
const char* get_song_title(void)
{
  return "-";
}
 
/* =========================================================
 * Player interface: get_song_author
 *
 * Return the author of the currently loaded song.
 * ========================================================= */
const char* get_song_author(void)
{
  return "-";
}
 
/* =========================================================
 * Player interface: get_song_description
 *
 * Returns the description of the currently loaded song.
 * ========================================================= */
const char* get_song_description(void)
{
  switch(g_header.file_format)
  {
    case 0x00:
      return "SMF format 0";
 
    case 0x01:
      return "SMF format 1";
 
    default:
      return "-";
  }
}
 
/* =========================================================
 * Player interface: get_subsongs
 *
 * Returns the number of subsongs in the currently loaded file.
 * Note: This format does not support subsongs, so this function
 * returns a fixed value of 0.
 * ========================================================= */
uint8_t get_subsongs(void)
{
  return 0;
}
 
/* =========================================================
 * Player interface: get_refresh_rate
 *
 * Returns the playback refresh rate required by this player in Hz.
 * ========================================================= */
float get_refresh_rate(void)
{
  /* Ticks per update = ticks_per_qnote * 1000000 / REPLAY_RATE_HZ / qnote_duration, kept in
     24.8 fixed point so tempos that don't divide evenly don't drift. Computed as
     ((STEP_BASE * 512) / qnote_duration * ticks_per_qnote) / 512
     so nothing overflows 32 bits: clamping at 32768 us per quarter note (~1800 BPM),
     REPLAY_RATE_HZ >= 60 and SMPTE division being rejected in load() guarantee that. */
  uint32_t qnote = g_qnote_duration;
  uint32_t steps;
 
  if(qnote < 32768UL) qnote = 32768UL;
 
  steps = (STEP_BASE * 512UL + qnote / 2) / qnote;
  steps = (steps * g_header.ticks_per_qnote + 256UL) >> 9;
 
  g_ticks_per_update = (uint16_t)(steps >> 8);
  g_ticks_fraction_step = (uint8_t)steps;
 
  return (float)REPLAY_RATE_HZ;
}
 
/* =========================================================
 * Parse and validate the 14 byte MThd chunk.
 * Returns true if the file is a supported SMF.
 * ========================================================= */
static bool parse_header(const uint8_t *d)
{
  uint16_t tracks;
 
  if(d[0] != 'M' || d[1] != 'T' || d[2] != 'h' || d[3] != 'd' ||
     d[4] != 0   || d[5] != 0   || d[6] != 0   || d[7] != 6) return false;
 
  /* Format 0 and 1 only: format 2 has independent sequences that must not play simultaneously */
  if(d[8] != 0 || d[9] > 1) return false;
  g_header.file_format = d[9];
 
  tracks = BE_WORD(&d[10]);
  if(tracks < 1 || tracks > MAX_NR_OF_TRACKS) return false;
  g_header.number_of_tracks = (uint8_t)tracks;
 
  /* Reject SMPTE time division (bit 15 set) and a zero division */
  g_header.ticks_per_qnote = BE_WORD(&d[12]);
  if(g_header.ticks_per_qnote < 1 || (g_header.ticks_per_qnote & 0x8000)) return false;
 
  return true;
}
 
/* =========================================================
 * Player interface: load
 *
 * Loads the specified MID file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char* file_name)
{
  uint8_t file_data[MIDI_HEADER_SIZE];
  bool    ok = false;
 
  g_player_interface->file_open(file_name);
  g_player_interface->file_read(file_data, MIDI_HEADER_SIZE);
 
  if(parse_header(file_data))
  {
    g_player_interface->use_audio_type(AUDIO_TYPE_MIDI);
 
    /* Load MIDI track data */
    ok = load_track_data();
  }
 
  /* Single exit: the file is always closed */
  g_player_interface->file_close();
 
  return ok;
}
 
/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(int8_t subsong)
{
  uint8_t     n = g_header.number_of_tracks;
  uint8_t     i;
  TRACK_DATA *t = g_track_data;
 
  /* No subsongs in this format */
  (void)subsong;
 
  /* Don't leave notes hanging from a previous run */
  midi_silence_all();
  g_ended = 0;
 
  /* Reset tempo to 120BPM */
  g_qnote_duration = 500000UL;
  g_player_interface->update_refresh_rate();
 
  g_MIDI_counter = 0;
  g_ticks_fraction = 0;
 
  for(i = 0; i < n; i++, t++)
  {
    t->segment = t->start_segment;
    t->track_data = t->start_track_data;
 
    t->track_finished = false;
    t->waiting_for = 0;
    t->last_command = 0;
 
    g_cur_track = t;
    g_ptr = t->track_data;
    g_seg = t->segment;
 
    /* Empty track */
    if(TRACK_AT_END(t))
    {
      t->track_finished = true;
      continue;
    }
 
    g_player_interface->memory_activate_segment(g_seg);
    get_delta_time();
 
    if(TRACK_AT_END(t)) t->track_finished = true;
 
    t->track_data = g_ptr;
    t->segment = g_seg;
  }
}
 
/* ========================================================
 * Player interface: update
 *
 * Advances song playback by one tick.
 * Returns true while the song is still playing, false when
 * playback has ended.
 * ========================================================= */
bool update(void)
{
  bool        song_finished = true;
  uint8_t     n = g_header.number_of_tracks;
  uint8_t     i;
  TRACK_DATA *t = g_track_data;
  uint16_t    sum = (uint16_t)g_ticks_fraction + g_ticks_fraction_step;
 
  g_ticks_fraction = (uint8_t)sum;
  g_MIDI_counter += (uint16_t)(g_ticks_per_update + (sum >> 8));
 
  for(i = 0; i < n; i++, t++)
  {
    if(t->track_finished) continue;
 
    /* Only touch the mapper when this track actually has an event due */
    if(g_MIDI_counter >= t->waiting_for)
    {
      g_cur_track = t;
      g_ptr = t->track_data;
      g_seg = t->segment;
      g_player_interface->memory_activate_segment(g_seg);
 
      do
      {
        handle_track_event();
 
        /* End-of-track meta event, corrupt data, or no End-of-Track and the data ran out */
        if(t->track_finished || TRACK_AT_END(t))
        {
          t->track_finished = true;
          break;
        }
 
        get_delta_time();
 
        if(TRACK_AT_END(t))
        {
          t->track_finished = true;
          break;
        }
      } while(g_MIDI_counter >= t->waiting_for);
 
      t->track_data = g_ptr;
      t->segment = g_seg;
    }
 
    if(!t->track_finished) song_finished = false;
  }
 
  if(song_finished && !g_ended)
  {
    g_ended = 1;
    midi_silence_all();
  }
 
  return !song_finished;
}
 
/* =========================================================
 * Support functions
 * ========================================================= */
 
/* Silence the external device: all notes/sound off, reset controllers, center pitch bend */
void midi_silence_all(void)
{
  uint8_t ch;
 
  for(ch = 0; ch < 16; ch++)
  {
    g_player_interface->send_midi_data_3((uint8_t)(0xB0 | ch), 123, 0);  /* All Notes Off */
    g_player_interface->send_midi_data_3((uint8_t)(0xB0 | ch), 120, 0);  /* All Sound Off */
    g_player_interface->send_midi_data_3((uint8_t)(0xB0 | ch), 121, 0);  /* Reset All Controllers */
    g_player_interface->send_midi_data_3((uint8_t)(0xE0 | ch), 0x00, 0x40);  /* Pitch bend center */
  }
}
 
bool load_track_data(void)
{
  uint16_t offset          = 0;
  uint8_t  current_segment = g_player_interface->memory_get_initial_segment();
  uint8_t  n               = g_header.number_of_tracks;
  uint8_t  i;
 
  for(i = 0; i < n; i++)
  {
    TRACK_DATA *t = &g_track_data[i];
    uint8_t     chunk[8];
    uint32_t    data_size;
    bool        truncated = false;
 
    t->start_segment    = current_segment;
    t->start_track_data = SONG_BASE + offset;
 
    /* Chunk header: "MTrk" + 32 bit length */
    g_player_interface->file_read(chunk, 8);
    if(chunk[0] != 'M' || chunk[1] != 'T' || chunk[2] != 'r' || chunk[3] != 'k') return false;
 
    data_size = BE_DWORD(&chunk[4]);
 
    while(data_size > 0)
    {
      /* Request the rest of the segment, but never more than the track holds */
      const uint16_t space   = SONG_DATA_SIZE - offset;
      const uint16_t request = (data_size < space) ? (uint16_t)data_size : space;
 
      const uint16_t bytes_read = g_player_interface->file_read_to_segment(offset, request);
 
      /* Truncated file: keep what we got instead of looping forever */
      if(!bytes_read)
      {
        truncated = true;
        break;
      }
 
      data_size -= bytes_read;
      offset    += bytes_read;
 
      if(offset == SONG_DATA_SIZE)
      {
        /* next_segment() relies on consecutive segment numbers (also catches allocation failure) */
        uint8_t next = g_player_interface->memory_allocate_segment();
        if(next != current_segment + 1) return false;
 
        current_segment = next;
        g_player_interface->memory_activate_segment(current_segment);
        offset = 0;
      }
    }
 
    /* First position after the track data */
    t->end_segment    = current_segment;
    t->end_track_data = SONG_BASE + offset;
 
    if(truncated)
    {
      /* Play what we have, drop the tracks that were never loaded */
      g_header.number_of_tracks = i + 1;
      break;
    }
  }
 
  return true;
}
 
void next_segment(void)
{
    g_seg++;
    g_player_interface->memory_activate_segment(g_seg);
    g_ptr = SONG_BASE;
}
 
uint8_t read_byte(void)
{
    uint8_t data = *g_ptr++;
 
    if(g_ptr == SEGMENT_END) next_segment();
 
    return data;
}
 
void skip_bytes(uint32_t count)
{
    /* Stop at the end of the track so a bogus length can't walk through unrelated segments */
    while(count && !TRACK_AT_END(g_cur_track))
    {
        uint16_t room = (uint16_t)(SEGMENT_END - g_ptr);
        uint16_t step = (count < room) ? (uint16_t)count : room;
 
        g_ptr += step;
        count -= step;
        if(g_ptr == SEGMENT_END) next_segment();
    }
}
 
uint32_t get_variable_len(void)
{
    uint8_t  data = read_byte();
    uint16_t value;
    uint32_t big;
 
    /* 1 byte: by far the most common case */
    if(!(data & 0x80)) return data;
 
    /* 2 bytes (up to 16383) still fit in 16 bits */
    value = data & 0x7F;
    data = read_byte();
    value = (value << 7) | (data & 0x7F);
    if(!(data & 0x80)) return value;
 
    /* 3 or 4 bytes: rare. The spec allows at most 4 bytes in total. */
    big = value;
    data = read_byte();
    big = (big << 7) | (data & 0x7F);
    if(data & 0x80)
    {
        data = read_byte();
        big = (big << 7) | (data & 0x7F);
    }
 
    return big;
}
 
void get_delta_time(void)
{
    g_cur_track->waiting_for += get_variable_len();
}
 
void change_speed(uint32_t speed)
{
    g_qnote_duration = speed;
    g_player_interface->update_refresh_rate();
}
 
void handle_track_event(void)
{
  TRACK_DATA *t = g_cur_track;
  uint8_t status, data_byte_1, data_byte_2;
 
  status = read_byte();
 
  if(status & 0x80)
  {
    /* New status byte */
    if(status >= 0xF0)
    {
      /* Meta and SysEx events cancel running status */
      t->last_command = 0;
      data_byte_1 = read_byte();
 
      if(status == 0xFF)
        handle_meta_event(data_byte_1);
      else if(status == 0xF0 || status == 0xF7)
        handle_sys_ex_event(status, data_byte_1);
      else
        t->track_finished = true;   /* 0xF1-0xFE can't occur in a MIDI file: corrupt track */
 
      return;
    }
 
    t->last_command = status;
    data_byte_1 = read_byte();
  }
  else
  {
    /* Running status: the byte we read is the first data byte */
    data_byte_1 = status;
    status = t->last_command;
 
    if(!status)
    {
      /* Data byte without a status to apply it to: corrupt track */
      t->track_finished = true;
      return;
    }
  }
 
  if((status & 0xE0) == 0xC0)
  {
    /* Program change (0xC0) and channel after-touch (0xD0) have a single data byte */
    g_player_interface->send_midi_data_2(status, data_byte_1);
  }
  else
  {
    /* Note off/on, key after-touch, control change, pitch wheel */
    data_byte_2 = read_byte();
    g_player_interface->send_midi_data_3(status, data_byte_1, data_byte_2);
  }
}
 
void handle_meta_event(uint8_t sub_type)
{
  uint32_t length = get_variable_len();
 
  switch(sub_type)
  {
    case 0x2F:  /* End of track */
      g_cur_track->track_finished = true;
      break;
 
    case 0x51:  /* Set tempo */
      if(length == 3)
      {
        uint8_t  duration_high   = read_byte();
        uint8_t  duration_middle = read_byte();
        uint8_t  duration_low    = read_byte();
        uint32_t duration = ((uint32_t)duration_high << 16) |
                            ((uint16_t)duration_middle << 8) |
                            duration_low;
 
        /* Many files repeat the same tempo: don't recompute for nothing */
        if(duration != g_qnote_duration) change_speed(duration);
      }
      else
      {
        skip_bytes(length);
      }
      break;
 
    default:
      skip_bytes(length);
  }
}
 
void handle_sys_ex_event(uint8_t status, uint8_t first_length_byte)
{
    /* The byte already read is the first byte of the variable-length size */
    uint32_t length = first_length_byte & 0x7F;
    uint8_t  data   = first_length_byte;
 
    while(data & 0x80)
    {
        data   = read_byte();
        length = (length << 7) | (data & 0x7F);
    }
 
    /* F0: the F0 status is implied, the payload already ends with F7.
       F7: continuation packet or escape, the payload is sent as-is. */
    if(status == 0xF0) g_player_interface->send_midi_data_1(0xF0);
 
    /* Don't run past the end of the track on a bogus length */
    while(length-- && !TRACK_AT_END(g_cur_track))
        g_player_interface->send_midi_data_1(read_byte());
}
 