/*
 * MUS: COMPUTE!'s Enhanced SID Player musiv format player implementation for RoboPlay
 */
 
#ifndef __MUS_SID_H
#define __MUS_SID_H

#include <stdbool.h>
#include <stdint.h>

#include "player_interface.h"

/* =========================================================
 * Constants
 * ========================================================= */

#define MAX_SEGMENTS               8   /* matches rol.c's MAX_SEGMENTS */
#define MUS_SID_DESC_MAX           128 /* max length of title/description strings */

#define MUS_SID_NUM_VOICES          3
#define MUS_SID_VOICE_REG_COUNT     7   /* registers per SID voice */
#define MUS_SID_CALL_STACK_SIZE    15   /* 5 slots x 3 voices, flat */
#define MUS_SID_PHRASE_COUNT       24

#define MUS_SID_SEG_NONE         0xFF   /* sentinel: "no segment" / "undefined phrase" */

/* SID register offsets, relative to the SID base address */
#define SID_REG_FREQ_LO              0
#define SID_REG_FREQ_HI              1
#define SID_REG_PW_LO                2
#define SID_REG_PW_HI                3
#define SID_REG_CONTROL              4
#define SID_REG_ATTACK_DECAY         5
#define SID_REG_SUSTAIN_RELEASE      6

#define SID_REG_FILTER_CUTOFF_LO    21   /* $D415 on C64 */
#define SID_REG_FILTER_CUTOFF_HI    22   /* $D416 */
#define SID_REG_FILTER_RES_ROUTE    23   /* $D417: per-voice filter enable + resonance */
#define SID_REG_MODE_VOLUME         24   /* $D418: master volume + filter mode + voice3-off */
#define SID_REG_OSC3                27   /* $D41B: oscillator 3 / RNG readback */
#define SID_REG_ENV3                28   /* $D41C: envelope generator 3 readback */

/* Voice register base = voice_index * MUS_SID_VOICE_REG_COUNT */
#define SID_VOICE_BASE(v)  ((uint8_t)((v) * MUS_SID_VOICE_REG_COUNT))

/* SID_STATUS bits (voice enable only, confirmed). The original also ORs
 * together bits 3/4/5/6/7 for various error/state conditions (illegal
 * duration, illegal phrase, stack overflow, cross-voice call, IRQ-in-
 * progress reentrancy guard). Bit 7 (reentrancy) does not apply here
 * since the framework calls us synchronously. The exact error-bit
 * combinations are ported when we reach RouteCommand. */
#define SIDSTAT_VOICE1_ON        0x01
#define SIDSTAT_VOICE2_ON        0x02
#define SIDSTAT_VOICE3_ON        0x04
#define SIDSTAT_ALL_VOICES_MASK  0x07
#define SIDSTAT_ERROR_MASK       0x78   /* bits 3-6, reserved for stage-2+ */

#define SID_WRITE(reg, val)  (g_player_interface->write_sid_register((uint8_t)(reg), (uint8_t)(val)))
#define SID_READ(reg)        (g_player_interface->read_sid_register((uint8_t)(reg)))

/* Lyric support */
#define MUS_SID_LYRIC_MAX_LINES   100

#define MUS_SID_LYRIC_LINE_LEN    41   /* 40 columns + NUL */

#define PETSCII_MIXED_CASE         1   /* 1: $41-$5A -> a-z (mixed-case charset), 0: fold to A-Z */
#define WDS_HAS_LOAD_ADDRESS       0   /* 1: skip first 2 bytes of .WDS (see hex dump check) */
#define SIDPLAYER_MIXED_CASE       1   /* 1: $41-$5A = A-Z, $C1-$DA = a-z (as in .WDS).
                                          0: fold everything to upper case */

/* =========================================================
 * Lookup tables
 * ========================================================= */

/* Note frequency table: index 0-11 = C..B of octave 7 (C64 Programmer's
 * Reference Appendix E). To get a lower octave, halve the 16-bit value
 * once per octave below 7 (this happens in the note-decode stage). */
static const uint16_t g_note_freq[12] =
{
  0x861E, 0x8E18, 0x968B, 0x9F7E,
  0xA8FA, 0xB306, 0xBDAC, 0xC8F3,
  0xD4E6, 0xE18F, 0xEEF8, 0xFD2E
};

/* Half-steps from C for each natural note. Index 0 (Rest) is never
 * actually read (rests are detected and skip this lookup entirely). */
static const int8_t g_half_steps_from_c[8] =
{
  -1, 0, 2, 4, 5, 7, 9, 11
  /*  Rest C  d  e  f  g  a  b */
};

/* Per-note "natural gap" values used to correct the generic +/-1
 * semitone accidental shift for the E-F and B-C pairs (which are only
 * a semitone apart in nature, not two). Index 0 (Rest) inherits its
 * value from an overlapping-table trick in the original binary layout
 * and is never read (rests never reach this point). Verified against
 * the half-step gaps: C-D=2, D-E=2, E-F=1(->-2 correction), F-G=2,
 * G-A=2, A-B=2, B-C=1(->-2 correction). */
static const uint8_t g_note_lookup[8] =
{
  0x0E, 0x02, 0x02, 0xFE, 0x02, 0x02, 0xFE, 0xFE
  /* Rest  C     d     e     f     g     a     b   */
};

/* Filter-cutoff auto-tracking tables (AUT), reverse order: octave 7
 * first down to octave 0, and per-half-step-within-octave. Not yet
 * consumed until the auto-filter stage of the note-decode routine. */
static const uint8_t g_octave_for_cutoff[8] =
{
  0x8C, 0x78, 0x64, 0x50, 0x3C, 0x28, 0x14, 0x00
};
static const uint8_t g_half_step_for_cutoff[12] =
{
  0x00, 0x02, 0x03, 0x05, 0x07, 0x08, 0x0A,
  0x0C, 0x0D, 0x0F, 0x11, 0x12
};

/* Referenced by the filter-cutoff-apply routine; meaning not yet fully
 * traced (deferred to the stage that ports the IRQ-loop filter blend). */
static const uint8_t g_filter_lookup_value[2] = { 0x00, 0xE0 };

/* TPS/RTP (transpose) sign-dependent lookup. In the original binary,
 * DataTPSLookupA and DataTPSLookupB are laid out back-to-back and
 * indexed with y=0 or 1, so the effective 3-byte stream is
 * {0xF9, 0x00, 0xF5}; flattened here as two explicit 2-entry tables. */
static const uint8_t g_tps_lookup_a[2] = { 0xF9, 0x00 };
static const uint8_t g_tps_lookup_b[2] = { 0x00, 0xF5 };

/* Tempo table: indexed by (tempo >> 3), i.e. tempo/8, giving the
 * jiffies-per-64th-note value used by the note-duration calculation.
 * Flattened from the original's 8 rows of 4 bytes each. */
static const uint8_t g_tempo_table[32] =
{
  0x00, 0x00, 0x00, 0x10,  0x00, 0x00, 0x20, 0x00,
  0x00, 0x30, 0x00, 0x00,  0x40, 0x00, 0x00, 0x50,
  0x00, 0x00, 0x60, 0x00,  0x00, 0x70, 0x00, 0x00,
  0x80, 0x00, 0x00, 0x90,  0x00, 0x00, 0xA0, 0x00
};

/* Phrase-call stack base offsets per voice (see phrase_call_sp comment
 * below). In the original, DataMinCallStack and DataMaxCallStack
 * overlap in memory ({0}+{5,10,15} read as {0,5,10} when indexed 0-2),
 * which is why the "min" and "max" tables here look related. */
static const uint8_t g_min_call_stack[3] = { 0, 5, 10 };
static const uint8_t g_max_call_stack[3] = { 5, 10, 15 };

static const uint8_t g_voice_bit_mask[3] = { 0x01, 0x02, 0x04 };

/* =========================================================
 * Data structures
 * ========================================================= */

 /* =========================================================
 * Segment-aware pointer
 * ========================================================= */

/* seg is an INDEX into g_segment_list, not a raw host segment id
 * (mirrors rol.c's ROL_PTR) -- resolved to a real segment number only
 * when the page actually needs to be mapped in. */
typedef struct
{
  uint8_t  seg;
  uint16_t ofs;
} MUS_SID_PTR;

/* Per-voice working state (WorkXxx,x arrays in the original). */
typedef struct
{
  /* Note / duration decode */
  uint8_t  type_oct_note;         /* WorkTypeOctNote: accidental|octave|note */
  uint8_t  note_duration;         /* WorkNoteDuration: duration|dot|tie|dbl-dot */
  uint16_t measure;               /* WorkMeasureLo/Hi combined (MS# command) */
  uint8_t  note_tie;              /* WorkVoiceNoteTie */
  int16_t  note_freq;             /* WorkNoteFreqLo/Hi: decoded note frequency */
  int16_t  target_note_freq;      /* WorkTargetNoteFreqLo/Hi: portamento target */

  /* SID voice-control / envelope mirrors */
  uint8_t  vc_control;            /* WorkVc1Control (waveform/gate/sync/ring/test) */
  uint8_t  attack_decay;          /* WorkAttackDecays */
  uint8_t  sus_release;           /* WorkSusRelease */
  uint8_t  release_point;         /* WorkReleasePoint (PNT) */
  uint8_t  hold_time;             /* WorkHoldTime (HLD) */
  uint8_t  hold_time_jiffies_left;/* WorkHoldTimeJifsLeft */
  uint8_t  note_jiffies_left;     /* WorkNoteJiffiesLeft */

  /* Pulse width */
  int16_t  pulse_width;           /* WorkPulseWidthLo/Hi: base value set by P-W */
  int16_t  pulse_width_applied;   /* WorkPulseWidth2Lo/Hi: value actually written */
  int8_t   pulse_sweep;           /* WorkPulseSweep (P-S) */
  uint8_t  pulse_sweep_sign;      /* WorkPulseSweepOther: $00/$FF sign of sweep */
  uint8_t  pulse_vibrato_rate;    /* WorkPulseVibratoRate (PVR) */
  uint8_t  pulse_vibrato_depth;   /* WorkPulseVibratoDepth (PVD) */
  uint8_t  pvd_a, pvd_b, pvd_c, pvd_d; /* WorkPVDA-D: PVD ramp state machine */

  /* Frequency vibrato */
  uint8_t  vibrato_rate;          /* WorkVibratoRate (VRT) */
  uint8_t  vibrato_depth_a, vibrato_depth_b, vibrato_depth_c,
            vibrato_depth_d, vibrato_depth_e, vibrato_depth_f; /* WorkVibratoDepthA-F (VDP) */
  uint8_t  pcd_state;             /* WorkPCDState (declared, not yet observed in use) */
  uint8_t  port_and_vibrato;      /* WorkPortAndVibrato (P&V) */

  /* Portamento */
  int16_t  portamento;            /* WorkPortamentoLo/Hi: 14-bit slide amount (POR) */
  uint8_t  portamento_tmp;        /* WorkPortamentoTmp */

  /* Transpose / detune */
  uint8_t  tps_a, tps_b, tps_c, tps_d; /* WorkTPSA-D: TPS/RTP state */
  uint8_t  tps_half_steps;        /* WorkTPSHalfSteps */
  int16_t  detune;                /* WorkDetuneLo/Hi: 12-bit signed (DTN) */

  /* Filter (per-voice contribution to the shared filter cutoff) */
  uint8_t  auto_filter;           /* WorkAutoFilter (AUT) */
  uint8_t  filter_sweep;          /* WorkFilterSweep (F-S) */
  uint8_t  filter_cutoff_vc;      /* WorkFilterCutoffVc (F-C) */

  /* Modulation routing (SRC / DST / SCA) */
  uint8_t  wav_src;               /* WorkVoiceWavSrc: 0=soft LFO 1=OSC3 2=ENV3 */
  uint8_t  wav_dst;               /* WorkVoiceWavDst: 0=off 1=freq 2=PW 3=filter cutoff */
  int8_t   wav_scale;             /* WorkVoiceWavScale (SCA), -7..7 */
  uint8_t  dst_a, dst_b, dst_c, dst_d; /* WorkVoiceDSTA-D: per-voice modulation offsets */

  /* Sequencing / control flow -- segment cursors, not raw pointers */
  MUS_SID_PTR cmd_ptr;             /* replaces WorkNxtCmdLo/Hi + zp $fd/$fe */
  MUS_SID_PTR hed_return_ptr;      /* WorkCmdAfterHEDLo/Hi: address after most recent HED */
  uint8_t  hed_repeat_count;      /* WorkHEDRepeatCnt */
  uint8_t  voice_for_hed_def;     /* WorkVoiceForHEDDef */
  uint8_t  voice_for_call_phrase; /* WorkVoiceForCallPhrase */
  uint8_t  phrase_call_sp;        /* WorkPhraseCallStack: ABSOLUTE index into the
                                      flat 15-slot call stack, base {0,5,10} --
                                      see g_min_call_stack/g_max_call_stack above */
  uint8_t  utv_value;             /* WorkUTVValues (UTV, per-voice utility jiffy) */
} MUS_SID_VOICE;

/* =========================================================
 * Player Globals
 * ========================================================= */

static uint8_t  g_sid_status;             /* SID_STATUS */
static uint8_t  g_flag_status;            /* FLAG_STATUS (FLG command) */

static uint8_t  g_filter_sweep_state;     /* WorkFilterSweepState: scratch used in freq/filter blend */
static uint8_t  g_filter_cutoff;          /* WorkFilterCutOff: accumulator feeding $D415/$D416 */
static uint8_t  g_filter_control;         /* WorkFilterControl: mirrors filter-enable+resonance reg */
static uint8_t  g_vol_and_filter;         /* WorkVolAndFilter: mirrors volume+filter-mode reg */

static uint8_t  g_tempo;                  /* WorkTempo (TEM) */
static uint8_t  g_tempo_table_value;      /* WorkTempoTableValue: looked up from g_tempo_table */
static uint8_t  g_utl_value;              /* WorkUTLValue (UTL, global utility jiffy) */
static uint16_t g_cia_timer_a;            /* WorkCiaTimerA: legacy jiffy-length value. Unused
                                              while the host tick is a fixed 60 Hz; revisit
                                              when porting JIF. */

static uint8_t  g_lfo, g_lfo_a, g_lfo_b, g_lfo_c;   /* WorkLFO/A/B/C: software LFO state machine */
static uint8_t  g_lfo_ramp_up, g_lfo_ramp_down;     /* WorkLFORampUp/Down (RUP/RDN) */
static uint8_t  g_max_modulation;                   /* WorkMaxModulation (MAX) */
static uint8_t  g_global_dst_a, g_global_dst_b;     /* WorkGlobalDSTA/B */

static uint8_t  g_oscillator_voice3;      /* WorkOscillatorVoice3: read back from OSC3 each tick */
static uint8_t  g_env_gen_output_voice3;  /* WorkEnvGenOutputVoice3: read back from ENV3 each tick */

static MUS_SID_VOICE g_voices[MUS_SID_NUM_VOICES];

/* Flat phrase-call stack, 5 slots per voice (see phrase_call_sp above) */
static MUS_SID_PTR g_call_stack_return_ptr[MUS_SID_CALL_STACK_SIZE]; /* WorkCallStkNxtCmdAdrLo/Hi */
static uint8_t     g_call_stack_state[MUS_SID_CALL_STACK_SIZE];      /* WorkCallStkState */

/* Phrase definitions 0-23; seg == MUS_SID_SEG_NONE means undefined */
static MUS_SID_PTR g_phrase_def_ptr[MUS_SID_PHRASE_COUNT];   /* PhraseDefLo/Hi */
static uint8_t     g_phrase_unknown[MUS_SID_PHRASE_COUNT];  /* WorkPhraseUnknown: saved
                                                               voice_for_call_phrase at DEF time */
static char g_description[MUS_SID_DESC_MAX];
static char g_title[MUS_SID_DESC_MAX];

static uint8_t g_segment_list[MAX_SEGMENTS];
static uint8_t g_num_segments;
static uint8_t g_current_segment;

static char     g_lyric_lines[MUS_SID_LYRIC_MAX_LINES][MUS_SID_LYRIC_LINE_LEN];
static uint8_t  g_lyric_line_count;
static uint8_t  g_lyric_current;              /* index of next line to show */
static bool     g_has_lyrics;

 /* =========================================================
 * Function declarations
 * ========================================================= */

static char petscii_to_msx(uint8_t c);
static uint8_t lyric_first_line(void);

static bool load_file_data(void);
static bool load_wds(const char *mus_name);

static void mus_sid_init_song(void);
static void mus_sid_hush(void);

static void mus_sid_tick(void);
static void decode_command_loop(uint8_t x);
static void lfo_ramp_up_logic(void);
static void lfo_ramp_down_logic(void);

#endif /* __MUS_SID_H */