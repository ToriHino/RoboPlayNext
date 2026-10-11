/*
 * IMS: Iyagi Music Sound player implementation for RoboPlay
 */

 #ifndef __IMS_H
#define __IMS_H

#include <stdbool.h>
#include <stdint.h>

/* =========================================================
 * Constants
 * ========================================================= */

#define IMS_REFRESH_HZ           60.0f

#define IMS_MAX_SONG_INSTRUMENTS 32

#define IMS_MAX_CHANNELS         11
#define IMS_MELODIC_CHANNELS     9
#define IMS_MAX_INSTRUMENTS      64
#define IMS_MAX_BNK_NAMES        672
#define MAX_SEGMENTS             8

/* Header sizes */
#define IMS_TUNE_NAME_SIZE       30
#define IMS_BNK_NAME_SIZE        9
#define IMS_BNK_SIG_SIZE         6
#define IMS_BNK_RECORD_SIZE      30

/* MIDI command bytes */
#define MIDI_NOTE_OFF            0x80
#define MIDI_NOTE_ON             0x90
#define MIDI_AFTERTOUCH          0xA0
#define MIDI_CTRL_CHANGE         0xB0
#define MIDI_PROG_CHANGE         0xC0
#define MIDI_CHAN_PRESSURE       0xD0
#define MIDI_PITCH_BEND          0xE0
#define MIDI_SYSEX               0xF0
#define MIDI_EOX                 0xF7
#define MIDI_OVERFLOW            0xF8
#define MIDI_STOP                0xFC
#define MIDI_ADLIB_CTRL          0x7F
#define MIDI_TEMPO_CTRL          0x00

/* Synth constants */
#define IMS_SILENCE_NOTE         (-12)
#define IMS_MID_PITCH            0x2000u
#define IMS_MAX_VOLUME           0x7F
#define IMS_CARRIER_OFFSET       3
#define IMS_MAX_NOTES            96

/* Rhythm constants */
#define IMS_BASS_DRUM_CH         6
#define IMS_SNARE_CH             7
#define IMS_TOMTOM_CH            8
#define IMS_CYMBAL_CH            9
#define IMS_HIHAT_CH             10
#define IMS_TOMTOM_NOTE          24
#define IMS_TOMTOM_TO_SNARE      7
#define IMS_SNARE_NOTE           (IMS_TOMTOM_NOTE + IMS_TOMTOM_TO_SNARE)

#define OPL_WRITE(reg, val) g_player_interface->write_opl_fm_register((reg), (val))

// OPL operator offsets for drum channels
static const uint8_t g_drum_op_table[4] = {0x14, 0x12, 0x15, 0x11};

// IMS frequency table
static const uint16_t g_fnum_table[192] = 
{
	0x02B2, 0x02B4, 0x02B7, 0x02B9, 0x02BC, 0x02BE, 0x02C1, 0x02C3, 0x02C6, 0x02C9,
	0x02CB, 0x02CE, 0x02D0, 0x02D3, 0x02D6, 0x02D8, 0x02DB, 0x02DD, 0x02E0, 0x02E3,
	0x02E5, 0x02E8, 0x02EB, 0x02ED, 0x02F0, 0x02F3, 0x02F6, 0x02F8, 0x02FB, 0x02FE,
	0x0301, 0x0303, 0x0306, 0x0309, 0x030C, 0x030F, 0x0311, 0x0314, 0x0317, 0x031A,
	0x031D, 0x0320, 0x0323, 0x0326, 0x0329, 0x032B, 0x032E, 0x0331, 0x0334, 0x0337,
	0x033A, 0x033D, 0x0340, 0x0343, 0x0346, 0x0349, 0x034C, 0x034F, 0x0352, 0x0356,
	0x0359, 0x035C, 0x035F, 0x0362, 0x0365, 0x0368, 0x036B, 0x036F, 0x0372, 0x0375,
	0x0378, 0x037B, 0x037F, 0x0382, 0x0385, 0x0388, 0x038C, 0x038F, 0x0392, 0x0395,
	0x0399, 0x039C, 0x039F, 0x03A3, 0x03A6, 0x03A9, 0x03AD, 0x03B0, 0x03B4, 0x03B7,
	0x03BB, 0x03BE, 0x03C1, 0x03C5, 0x03C8, 0x03CC, 0x03CF, 0x03D3, 0x03D7, 0x03DA,
	0x03DE, 0x03E1, 0x03E5, 0x03E8, 0x03EC, 0x03F0, 0x03F3, 0x03F7, 0x03FB, 0x03FE,
	0xFE01, 0xFE03, 0xFE05, 0xFE07, 0xFE08, 0xFE0A, 0xFE0C, 0xFE0E, 0xFE10, 0xFE12,
	0xFE14, 0xFE16, 0xFE18, 0xFE1A, 0xFE1C, 0xFE1E, 0xFE20, 0xFE21, 0xFE23, 0xFE25,
	0xFE27, 0xFE29, 0xFE2B, 0xFE2D, 0xFE2F, 0xFE31, 0xFE34, 0xFE36, 0xFE38, 0xFE3A,
	0xFE3C, 0xFE3E, 0xFE40, 0xFE42, 0xFE44, 0xFE46, 0xFE48, 0xFE4A, 0xFE4C, 0xFE4F,
	0xFE51, 0xFE53, 0xFE55, 0xFE57, 0xFE59, 0xFE5C, 0xFE5E, 0xFE60, 0xFE62, 0xFE64,
	0xFE67, 0xFE69, 0xFE6B, 0xFE6D, 0xFE6F, 0xFE72, 0xFE74, 0xFE76, 0xFE79, 0xFE7B,
	0xFE7D, 0xFE7F, 0xFE82, 0xFE84, 0xFE86, 0xFE89, 0xFE8B, 0xFE8D, 0xFE90, 0xFE92,
	0xFE95, 0xFE97, 0xFE99, 0xFE9C, 0xFE9E, 0xFEA1, 0xFEA3, 0xFEA5, 0xFEA8, 0xFEAA,
	0xFEAD, 0xFEAF
};

// Precomputed division tables for note to block/fnum conversion
static const uint8_t g_note_div12[96] = 
{
	0,0,0,0,0,0,0,0,0,0,0,0, 1,1,1,1,1,1,1,1,1,1,1,1,
	2,2,2,2,2,2,2,2,2,2,2,2, 3,3,3,3,3,3,3,3,3,3,3,3,
	4,4,4,4,4,4,4,4,4,4,4,4, 5,5,5,5,5,5,5,5,5,5,5,5,
	6,6,6,6,6,6,6,6,6,6,6,6, 7,7,7,7,7,7,7,7,7,7,7,7
};

// Precomputed modulo tables for note to block/fnum conversion
static const uint8_t g_note_mod12[96] = 
{
	0,1,2,3,4,5,6,7,8,9,10,11, 0,1,2,3,4,5,6,7,8,9,10,11,
	0,1,2,3,4,5,6,7,8,9,10,11, 0,1,2,3,4,5,6,7,8,9,10,11,
	0,1,2,3,4,5,6,7,8,9,10,11, 0,1,2,3,4,5,6,7,8,9,10,11,
	0,1,2,3,4,5,6,7,8,9,10,11, 0,1,2,3,4,5,6,7,8,9,10,11
};

/* =========================================================
 * Data structures
 * ========================================================= */

 // Structure representing an OPL2 operator
typedef struct
{
    uint8_t ammulti, ksltl, ardr, slrr, fbc, waveform;
} IMS_OPL2Op;

// Structure representing an IMS instrument, which consists of a modulator and a carrier operator
typedef struct
{
    IMS_OPL2Op mod, car;
} IMS_Instrument;

// Structure representing a channel in the IMS player
typedef struct
{
    uint8_t  ins_index;
    uint8_t  volume;
    uint8_t  ksltl_cache;
    uint8_t  kon_oct_fnum;
    int8_t   note_cache;
    bool     key_on_cache;
    uint16_t current_pitch_bend;   /* NEW: proper per-channel pitch */
} IMS_Channel;

// Structure representing a pointer to a segment in the IMS file, consisting of a segment number and an offset
typedef struct
{
    uint8_t  seg;
    uint16_t ofs;
} IMS_PTR;

/* =========================================================
 * Globals
 * ========================================================= */

static char     g_tune_name[IMS_TUNE_NAME_SIZE + 1];
static uint8_t  g_tick_beat, g_sound_mode, g_num_channels;
static uint16_t g_basic_tempo;
static uint8_t  g_pitch_range;
static int32_t  g_data_size;

static IMS_PTR  g_midi_start, g_midi_cur, g_midi_end;

static uint32_t g_ticks_per_update, g_midi_counter, g_next_event_tick;
static uint8_t  g_running_status;
static bool     g_ended;


static IMS_Instrument g_instruments[IMS_MAX_INSTRUMENTS];
static uint8_t        g_num_instruments;

static char    g_ims_names[IMS_MAX_SONG_INSTRUMENTS][IMS_BNK_NAME_SIZE];
static uint8_t g_ims_num_instruments;

static int32_t  g_bnk_offset_names, g_bnk_offset_data;
static uint16_t g_bnk_num_total;
static bool     g_bnk_case_sensitive;

static IMS_Channel g_channels[IMS_MAX_CHANNELS];

static uint8_t  g_rhythm_mode, g_amvib_rhythm_cache;
static uint8_t  g_ims_to_slot[IMS_MAX_SONG_INSTRUMENTS];
static char     g_bnk_filename[64];

static uint8_t  g_segment_list[MAX_SEGMENTS];
static uint8_t  g_num_segments;
static uint8_t  g_current_segment;

/* =========================================================
 * Function declarations
 * ========================================================= */

static void set_segment(uint8_t seg_index);
static uint8_t ptr_read_u8(IMS_PTR *p);
static uint16_t ptr_read_u16(IMS_PTR *p);
static int32_t ptr_read_i32(IMS_PTR *p);
static void ptr_skip(IMS_PTR *p, uint16_t n);
static void ptr_skip_32(IMS_PTR *p, int32_t n);
static uint8_t bnk_read_u8(void);
static uint16_t bnk_read_u16(void);
static int32_t bnk_read_i32(void);
static bool bnk_load_info(void);
static void read_fm_operator(IMS_OPL2Op *out);
static void bnk_read_instrument(uint8_t slot, uint16_t record_index);
static void resolve_instruments(void);

static uint8_t get_ksltl(uint8_t ch);
static void send_operator(uint8_t ch, const IMS_Instrument *ins);
static void set_freq(uint8_t ch, int8_t note, bool key_on);
static void change_pitch(uint8_t ch, uint16_t pitch_bend);
static void set_volume(uint8_t ch, uint8_t volume);
static void note_on_melodic(uint8_t ch, int8_t note, bool retrigger);
static void note_off_melodic(uint8_t ch);
static void note_on_percussive(uint8_t ch, int8_t note);
static void note_off_percussive(uint8_t ch);
static void set_rhythm_mode(uint8_t mode);

static bool load_file_data(void);
static void update_refresh(uint16_t multiplier_q8_8);
static void build_bnk_filename(const char *ims_filename);
static bool parse_ims(void);
static bool read_next_delay(void);
static void dispatch_event(uint8_t cmd, uint8_t ch, uint8_t p1);
static void process_midi_events(void);

#endif /* __IMS_H */