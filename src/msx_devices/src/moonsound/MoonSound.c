/*
 * MoonSound.c - Driver for MoonSound by MoonSoft and compatible devices
 *
 * MoonSound is a MSX sound expansion featuring a Yamaha YMF278B (OPL4) FM/Wave chip.
 * 
 * The OPL4 exposes two interfaces:
 *   - FM synthesis: two register arrays (array 0 and array 1)
 *   - Wave playback: a separate register array
 */

#include "msx_devices_availability.h"

#include "vis_hooks.h"

#include "yrw801.h"

#include "page_mapping.h"

#include "opl.h"
#include "opl_timer.h"
#include "config.h"

#include "moonsound/MoonSound.h"
#include "MoonSound_sid.h"
#include "MoonSound_internal.h"
#include "MoonSound_adpcm_internal.h"

#define OPL_FNUM_MAX        0x3FF

// Spin-wait until the OPL4 is ready for a new command or memory load
#define OPL4_WAIT    while(moonsound_status_reg & 0x01);
#define OPL4_WAIT_LD while(moonsound_status_reg & 0x02);

#define OPL_WAVE_DRUM_VOLUME  8
#define NR_OF_PERCUSSION_TO_WAVE_DRUMS  5

static uint8_t g_prev_drums;
static uint8_t g_drum_att[NR_OF_PERCUSSION_TO_WAVE_DRUMS]; /* OPLL attenuation 0-15 */

/* ------------------------------------------------------------------ */
/* FM Percussion to WAVE presets                                      */
/* ------------------------------------------------------------------ */

const YRW801_REGION_DATA fm_to_wave_drums[NR_OF_PERCUSSION_TO_WAVE_DRUMS] =
{
  /* BASE DRUM */
  {0x23, 0x23, {0x011,4098,100, 0,0,0x00,0xea,0x00,0xf0,0x16,0x06,0x0}},    // YRW801: Accoustic Bass Drum

  /* SNARE DRUM*/
  {0x26, 0x26, {0x0d1,4298,100, 0,0,0x00,0xd6,0x00,0xf0,0x05,0x05,0x0}},    // YRW801: Accoustic Snare

  /* TOM_TOM */
  {0x2f, 0x2f, {0x0c7,5185,100, 2,0,0x00,0xe0,0x00,0xf6,0x17,0x07,0x0}},    // YRW801: LoW-Mid Tom

  /* TOP_CYMBAL */
  {0x34, 0x34, {0x07a,3009,100,-2,0,0x00,0xea,0x00,0xf2,0x15,0x05,0x0}},    // YRW801: Chinese Cymbal

  /* HIGH HAT */
  {0x2a, 0x2a, {0x079,6160,100, 2,0,0x00,0xe0,0x00,0xf5,0x19,0x09,0x0}},    // YRW801: Closed Hi Hat
};

/* ------------------------------------------------------------------ */
/* Global state                                                       */
/* ------------------------------------------------------------------ */
OPL_MODE g_opl_mode = OPL_MODE_OPL4;

static int8_t  g_stereo_detune = 0;
static uint8_t g_fnum_low[OPL_4_FM_CHANNELS_PER_ARRAY];         /* last A0+n written by the player */
static uint8_t g_block_key[OPL_4_FM_CHANNELS_PER_ARRAY];        /* last B0+n written by the player */
static uint8_t g_sent_fnum_low[OPL_4_FM_CHANNELS_PER_ARRAY];    /* what chip 1 currently holds */
static uint8_t g_sent_block_key[OPL_4_FM_CHANNELS_PER_ARRAY];

/* ------------------------------------------------------------------ */
/* Internal helper function to write directly to an OPL4 register in  */
/* array 0, include wait before writing data.                         */
/* ------------------------------------------------------------------ */
void moonsound_write_register_array_0_internal(const uint8_t reg, const uint8_t value)
{
  moonsound_fm_reg_array_0 = reg;

  OPL4_WAIT;
  moonsound_fm_data_array_0 = value;
}

/* ------------------------------------------------------------------ */
/* Internal helper function to write directly to an OPL4 register in  */
/* array 1, include wait before writing data.                         */
/* ------------------------------------------------------------------ */
void moonsound_write_register_array_1_internal(const uint8_t reg, const uint8_t value)
{
  moonsound_fm_reg_array_1 = reg;

  OPL4_WAIT;
  moonsound_fm_data_array_1 = value;
}

/* ------------------------------------------------------------------ */
/* Internal helper function to write directly to an OPL4 wave         */
/* register,include wait before writing data.                         */
/* ------------------------------------------------------------------ */
void moonsound_write_wave_register_internal(const uint8_t reg, const uint8_t value)
{
  moonsound_wave_reg = reg;
  OPL4_WAIT;
  moonsound_wave_data = value;
}

/* ------------------------------------------------------------------ */
/* Reset the OPL4 timer flags.                                        */
/* ------------------------------------------------------------------ */
void moonsound_reset_timer_flag(void)
{
  if (g_msx_devices_availability.moonsound_available)
  {
    moonsound_write_register_array_0_internal(OPL_REG_TIMER_CONTROL, OPL_IRQ_RESET);
  }
}

/* ------------------------------------------------------------------ */
/* Configure OPL4 timer registers to generate an IRQ at the given     */ 
/* frequency (Hz).                                                    */
/* ------------------------------------------------------------------ */
void moonsound_set_timer(const uint16_t deci_hz)
{
  uint8_t reg, value, control;

  if (!g_msx_devices_availability.moonsound_available)
  {
    return;
  }

  if (deci_hz == 0)
  {
    moonsound_stop_timer();
    return;
  }

  opl_timer_config(deci_hz, &reg, &value, &control);
  moonsound_write_register_array_0_internal(reg, value);
  moonsound_write_register_array_0_internal(OPL_REG_TIMER_CONTROL, control);

  moonsound_reset_timer_flag();
}

/* ------------------------------------------------------------------ */
/* Stop the OPL4 timer.                                               */
/* ------------------------------------------------------------------ */
void moonsound_stop_timer(void)
{
  if (g_msx_devices_availability.moonsound_available)
  {
    moonsound_write_register_array_0_internal(OPL_REG_TIMER_CONTROL, 0);
  }
}

/* ------------------------------------------------------------------ */
// Switch the OPL4 between OPL2 / OPL3 / OPL4 / OPLL operating modes. */
/* ------------------------------------------------------------------ */
void moonsound_set_opl_mode(const OPL_MODE mode)
{
  g_opl_mode = mode;

  if (g_msx_devices_availability.moonsound_available)
  {
    moonsound_write_register_array_1_internal(OPL_REG_MODE, mode);
  }
}

/* ------------------------------------------------------------------ */
// Read the status register of the OPL4.                              */
/* ------------------------------------------------------------------ */
uint8_t moonsound_read_status_register(void)
{
  if (!g_msx_devices_availability.moonsound_available)
  {
    return 0;
  }

  return moonsound_status_reg;
}

/* ------------------------------------------------------------------ */
/* Write to FM register array 0                                       */
/* Writes to addresses below OPL_REG_AM_VIB are ignored, except the   */
/* KBD split register.                                                */
/* ------------------------------------------------------------------ */
void moonsound_write_fm_register_array_0(const uint8_t reg, const uint8_t value)
{
  if (!g_msx_devices_availability.moonsound_available)
  {
    return;
  }

  if (reg < OPL_REG_AM_VIB && reg != OPL_REG_KBD_SPLIT) return;

  VIS_OPL0(reg, value);

  moonsound_write_register_array_0_internal(reg, value);
}

/* ------------------------------------------------------------------ */
/* Read from FM register array 0.                                     */
/* ------------------------------------------------------------------ */
uint8_t moonsound_read_fm_register_array_0(const uint8_t reg)
{
  if (!g_msx_devices_availability.moonsound_available)
  {
    return 0;
  }

  moonsound_fm_reg_array_0 = reg;

  OPL4_WAIT
  return moonsound_fm_data_array_0;
}

/* ------------------------------------------------------------------ */
/* Write to FM register array 1                                       */
/* Writes to addresses below OPL_REG_AM_VIB are ignored, except the   */
/* connection-select register.                                        */ 
/* ------------------------------------------------------------------ */
void moonsound_write_fm_register_array_1(const uint8_t reg, const uint8_t value)
{
  if (!g_msx_devices_availability.moonsound_available)
  {
    return;
  }

  VIS_OPL1(reg, value);

  if (reg < OPL_REG_AM_VIB && reg != OPL_REG_CONNECTION_SELECT) return;

  moonsound_write_register_array_1_internal(reg, value);
}

/* ------------------------------------------------------------------ */
/* Read from FM register array 1.                                     */
/* ------------------------------------------------------------------ */
uint8_t moonsound_read_fm_register_array_1(const uint8_t reg)
{
  if (!g_msx_devices_availability.moonsound_available)
  {
    return 0;
  }

  moonsound_fm_reg_array_1 = reg;

  OPL4_WAIT
  return moonsound_fm_data_array_1;
}

/* ------------------------------------------------------------------ */
/* Write to a Wave register.                                          */
/* ------------------------------------------------------------------ */
void moonsound_write_wave_register(const uint8_t reg, const uint8_t value)
{
  if (g_msx_devices_availability.moonsound_available)
  {
    VIS_OPL4W(reg, value);
    moonsound_write_wave_register_internal(reg, value);
  }
}

/* ------------------------------------------------------------------ */
/* Read from a Wave register.                                         */
/* ------------------------------------------------------------------ */
uint8_t moonsound_read_wave_register(const uint8_t reg)
{
  if (!g_msx_devices_availability.moonsound_available)
  {
    return 0;
  }

  moonsound_wave_reg = reg;

  OPL4_WAIT
  return moonsound_wave_data;
}

/* ------------------------------------------------------------------ */
/* Stream 'size' bytes of sample data into OPL4 wave memory starting  */ 
/* at the current address pointer.                                    */
/* ------------------------------------------------------------------ */
void moonsound_write_wave_data(const uint8_t *const data, const uint16_t size)
{
  if (!g_msx_devices_availability.moonsound_available)
  {
    return;
  }

  moonsound_wave_reg = OPL_WAVE_MEMORY_DATA;

  OPL4_WAIT;
  for (uint16_t i = 0; i < size; i++)
  {
    moonsound_wave_data = data[i];
  }
}

/* -------------------------------------------------------------------------
 * OPL2 -> dual OPL2 (OPL4 in OPL3 mode, array 0 = left, array 1 = right)
 * ---------------------------------------------------------------------- */

/* Send the detuned frequency of one channel to array 1, skipping
 * registers whose value did not change. */
static void moonsound_write_detuned(const uint8_t ch, const bool force_block_key)
{
  int16_t fnum = (int16_t)(((uint16_t)(g_block_key[ch] & OPL_FNUM_HIGH_MASK) << 8)
                           | g_fnum_low[ch]);
  uint8_t low;
  uint8_t block_key;

  fnum += g_stereo_detune;
  if (fnum < 0)
  {
    fnum = 0;
  }
  else if (fnum > OPL_FNUM_MAX)
  {
    fnum = OPL_FNUM_MAX;
  }

  low = (uint8_t)fnum;
  block_key = (uint8_t)((g_block_key[ch] & ~OPL_FNUM_HIGH_MASK) | (uint8_t)(fnum >> 8));

  /* A0 before B0, as on a real OPL2 */
  if (low != g_sent_fnum_low[ch])
  {
    moonsound_write_fm_register_array_1((uint8_t)(OPL_REG_FNUM_LOW + ch), low);
    g_sent_fnum_low[ch] = low;
  }
  if (force_block_key || block_key != g_sent_block_key[ch])
  {
    moonsound_write_fm_register_array_1((uint8_t)(OPL_REG_KEYON_BLOCK + ch), block_key);
    g_sent_block_key[ch] = block_key;
  }
}

/* Clear chip 1's frequency/key state when stereo conversion starts */
void moonsound_stereo_init(void)
{
  uint8_t ch;

  g_stereo_detune = g_config.stereo_detune;

  for (ch = 0; ch < OPL_4_FM_CHANNELS_PER_ARRAY; ch++)
  {
    g_fnum_low[ch] = 0;
    g_block_key[ch] = 0;
    g_sent_fnum_low[ch] = 0;
    g_sent_block_key[ch] = 0;
    moonsound_write_fm_register_array_1((uint8_t)(OPL_REG_FNUM_LOW + ch), 0);
    moonsound_write_fm_register_array_1((uint8_t)(OPL_REG_KEYON_BLOCK + ch), 0);
  }
}

void moonsound_write_fm_stereo(const uint8_t reg, const uint8_t value)
{
  if (reg >= OPL_REG_FEEDBACK_CONNECTION && reg < (OPL_REG_FEEDBACK_CONNECTION + OPL_4_FM_CHANNELS_PER_ARRAY))
  {
    /* In OPL3 mode the channel is silent unless a pan bit is set, so the
     * pan bits are forced here instead of trusting the OPL2 player's value */
    const uint8_t base = (uint8_t)(value & ~OPL_STEREO_BITS);

    moonsound_write_fm_register_array_0(reg, (uint8_t)(base | OPL_VOICE_TO_LEFT));
    moonsound_write_fm_register_array_1(reg, (uint8_t)(base | OPL_VOICE_TO_RIGHT));
    return;
  }

  if (g_stereo_detune)
  {
    if (reg >= OPL_REG_FNUM_LOW && reg < (OPL_REG_FNUM_LOW + OPL_4_FM_CHANNELS_PER_ARRAY))
    {
      const uint8_t ch = (uint8_t)(reg - OPL_REG_FNUM_LOW);
      g_fnum_low[ch] = value;
      moonsound_write_fm_register_array_0(reg, value);
      moonsound_write_detuned(ch, false);
      return;
    }

    if (reg >= OPL_REG_KEYON_BLOCK && reg < (OPL_REG_KEYON_BLOCK + OPL_4_FM_CHANNELS_PER_ARRAY))
    {
      const uint8_t ch = (uint8_t)(reg - OPL_REG_KEYON_BLOCK);
      g_block_key[ch] = value;
      moonsound_write_fm_register_array_0(reg, value);
      moonsound_write_detuned(ch, true);
      return;
    }
  }    

  moonsound_write_fm_register_array_0(reg, value);

  /* Registers below 0x20 (timers, test, CSM) are chip-global. On array 1 they
   * would hit OPL3 registers such as the 4-op connection select, so they
   * are not mirrored. The rhythm register only exists once in OPL3. */
  if (reg >= OPL_REG_AM_VIB && reg != OPL_REG_PERCUSSION)
  {
    moonsound_write_fm_register_array_1(reg, value);
  }
}

/* -------------------------------------------------------------------------
 * FM Percussion to OPL4 WAVE
 * ---------------------------------------------------------------------- */

static void moonsound_drum_apply_volume(const uint8_t ch)
{
  uint16_t tl = OPL_WAVE_DRUM_VOLUME + ((uint16_t)g_drum_att[ch] << 3);
  if (tl > 127) tl = 127;
  moonsound_write_wave_register(0x50 + ch, (uint8_t)((tl << 1) | 0x01));
}

/* Call from msx_music_write_register for OPLL regs 0x36-0x38 */
void moonsound_percussion_to_wave_volume(const uint8_t reg, const uint8_t value)
{
  switch (reg)
  {
    case 0x36: g_drum_att[0] = value & 0x0F;                                   /* BD  */
               moonsound_drum_apply_volume(0); break;
    case 0x37: g_drum_att[4] = value >> 4;   g_drum_att[1] = value & 0x0F;     /* HH, SD */
               moonsound_drum_apply_volume(4); moonsound_drum_apply_volume(1); break;
    case 0x38: g_drum_att[2] = value >> 4;   g_drum_att[3] = value & 0x0F;     /* TOM, TCY */
               moonsound_drum_apply_volume(2); moonsound_drum_apply_volume(3); break;
  }
}

void moonsound_percussion_to_wave_init(void)
{
  g_prev_drums = 0;
  for (uint8_t ch = 0; ch < NR_OF_PERCUSSION_TO_WAVE_DRUMS; ch++)
  {
    g_drum_att[ch] = 0;
    moonsound_write_wave_register(0x68 + ch, 0);                      /* key off */
    moonsound_write_wave_register(0x20 + ch, fm_to_wave_drums[ch].wave_data.tone >> 8);
    moonsound_write_wave_register(0x08 + ch, fm_to_wave_drums[ch].wave_data.tone & 0xff);
    OPL4_WAIT_LD
    moonsound_write_wave_register(0x38 + ch, 0);                      /* octave 0, fnum 0 */
    moonsound_drum_apply_volume(ch);
    moonsound_write_wave_register(0x98 + ch, fm_to_wave_drums[ch].wave_data.reg_attack_decay1);
    moonsound_write_wave_register(0xB0 + ch, fm_to_wave_drums[ch].wave_data.reg_level_decay2);
    moonsound_write_wave_register(0xC8 + ch, fm_to_wave_drums[ch].wave_data.reg_release_correction);
    moonsound_write_wave_register(0xE0 + ch, fm_to_wave_drums[ch].wave_data.reg_tremolo);
  }
}

void moonsound_write_percussion_to_wave(const uint8_t value)
{
  static const uint8_t opl_drum_bits[NR_OF_PERCUSSION_TO_WAVE_DRUMS] = { 0x10, 0x08, 0x04, 0x02, 0x01 };

  const uint8_t drums     = (value & 0x20) ? (value & 0x1F) : 0;  /* rhythm mode gates the bits */
  const uint8_t triggered = drums & (uint8_t)~g_prev_drums;       /* rising edges only */
  g_prev_drums = drums;

  if (!triggered) return;

  for (uint8_t ch = 0; ch < NR_OF_PERCUSSION_TO_WAVE_DRUMS; ch++)
  {
    if (triggered & opl_drum_bits[ch])
    {
      moonsound_write_wave_register(0x68 + ch, 0);      /* restart the sample */
      moonsound_write_wave_register(0x68 + ch, 0x80);   /* key on, pan centre */
    }
  }
}

/* ------------------------------------------------------------------ */
/* FM register write for OPL1 / OPL2 players.                         */
/* These players write 0xC0-0xC8 with the pan bits clear. In OPL3 and */
/* OPL4 mode such a channel is silent, so both outputs are switched   */
/* on here. In OPL2 mode the pan bits are ignored, so this is safe in */
/* every mode.                                                        */
/* ------------------------------------------------------------------ */
void moonsound_write_fm_opl2(const uint8_t reg, const uint8_t value)
{
  if (reg >= OPL_REG_FEEDBACK_CONNECTION && reg < (OPL_REG_FEEDBACK_CONNECTION + OPL_4_FM_CHANNELS_PER_ARRAY))
  {
    moonsound_write_fm_register_array_0(reg, (uint8_t)((value & ~OPL_STEREO_BITS) | OPL_VOICE_TO_LEFT | OPL_VOICE_TO_RIGHT));
    return;
  }

  moonsound_write_fm_register_array_0(reg, value);
}

/* -------------------------------------------------------------------------
 * ADPCM sample playback (MSX-AUDIO / Y8950 compatible interface), resident part
 *
 * Offers the same entry points as the MSX-AUDIO driver, so the host can bind
 * either one to write_adpcm_register / write_adpcm_data:
 *
 *   moonsound_write_adpcm()             Y8950 ADPCM registers (0x07-0x12)
 *   moonsound_write_adpcm_data()        ADPCM data stream      } MoonSound_adpcm_load.c,
 *   moonsound_set_adpcm_sample_table()  sample part table      } CODE_PAGE_1
 *
 * The OPL4 cannot play 4-bit ADPCM, so the load-time code decodes the data to
 * 8-bit PCM while writing it into OPL4 wave RAM, and writes one RAM header per
 * sample part. Only this part runs while a song plays: a trigger looks up the
 * header of the part in the slot table and plays it on one dedicated wave
 * channel. Parts that are not in the table are ignored.
 *
 * This file owns the ADPCM state; the load-time code reaches it through
 * MoonSound_adpcm_internal.h. Wave RAM layout is described there.
 * ---------------------------------------------------------------------- */

/* Y8950 ADPCM registers without an opl.h define */
#define MOONSOUND_ADPCM_REG_START_LOW     0x09
#define MOONSOUND_ADPCM_REG_START_HIGH    0x0A
#define MOONSOUND_ADPCM_REG_STOP_LOW      0x0B
#define MOONSOUND_ADPCM_REG_STOP_HIGH     0x0C
#define MOONSOUND_ADPCM_REG_DELTA_N_LOW   0x10
#define MOONSOUND_ADPCM_REG_DELTA_N_HIGH  0x11
#define MOONSOUND_ADPCM_REG_LEVEL         0x12

/* Control register bit that has no opl.h define */
#define MOONSOUND_ADPCM_CTRL_REC          0x40

/* Wave channel used for sample playback */
#define MOONSOUND_ADPCM_WAVE_CHANNEL      (OPL_4_WAVE_CHANNELS - 1)

/* Shared with MoonSound_adpcm_load.c */
uint32_t g_adpcm_write_pos;
uint16_t g_adpcm_yn;
uint16_t g_adpcm_step;
uint8_t  g_adpcm_slots_used;
uint16_t g_adpcm_slot_start[MOONSOUND_ADPCM_HEADER_SLOTS];
uint16_t g_adpcm_slot_stop[MOONSOUND_ADPCM_HEADER_SLOTS];

static uint16_t g_adpcm_start;          /* regs 0x09/0x0A, units of 8 samples */
static uint16_t g_adpcm_stop;           /* regs 0x0B/0x0C, inclusive block    */
static uint16_t g_adpcm_delta_n;        /* regs 0x10/0x11                     */
static uint8_t  g_adpcm_level;          /* reg 0x12, 0 = silent, 255 = full   */

/* The start address register also sets where written data lands, and
 * every sample starts decoding from a fresh state */
static void moonsound_adpcm_set_write_pos(void)
{
  g_adpcm_write_pos = (uint32_t)g_adpcm_start << 3;
  g_adpcm_yn = 0x8000;
  g_adpcm_step = 127;
}

/* ------------------------------------------------------------------ */
/* Forget everything that was set up. Call when the driver gets bound */
/* to the player: wave RAM may have been overwritten by a previous    */
/* player, so the sample table cannot be trusted.                     */
/* ------------------------------------------------------------------ */
void moonsound_adpcm_reset(void)
{
  g_adpcm_start = 0;
  g_adpcm_stop = 0;
  g_adpcm_delta_n = 0;
  g_adpcm_level = 0xFF;
  g_adpcm_slots_used = 0;

  moonsound_adpcm_set_write_pos();
}

/* ------------------------------------------------------------------ */
/* Delta-N -> OPL4 octave / F-number.                                 */
/* Sample rate = delta_n / 65536 * 99432 Hz (3.579545 MHz / 36).      */
/* This matches the pitch table of the old MBM player for OPL4,       */
/* which is about 2x the 49716 Hz FM sample rate of the Y8950.        */
/* OPL4 wave rate = 44100 Hz * 2^octave * (1 + fnum / 1024).          */
/* ------------------------------------------------------------------ */
static void moonsound_adpcm_apply_pitch(void)
{
  /* ratio * 65536, with ratio = rate / 44100 (99432 / 44100 = 2.25469) */
  uint32_t x = (uint32_t)g_adpcm_delta_n << 1;
  int8_t octave;
  uint16_t fnum;

  x += ((uint32_t)g_adpcm_delta_n * 16691UL) >> 16;

  if (x >= 0x20000UL)
  {
    octave = 1;
    fnum = (uint16_t)((x - 0x20000UL) >> 7);
  }
  else if (x >= 0x10000UL)
  {
    octave = 0;
    fnum = (uint16_t)((x - 0x10000UL) >> 6);
  }
  else
  {
    uint16_t v = (uint16_t)x;

    octave = -1;
    while (v < 0x8000 && octave > -8)
    {
      v <<= 1;
      octave--;
    }
    fnum = (v >= 0x8000) ? (uint16_t)((v - 0x8000) >> 5) : 0;
  }

  moonsound_write_wave_register(OPL_WAVE_OCTAVE + MOONSOUND_ADPCM_WAVE_CHANNEL,
                                (uint8_t)(((uint8_t)octave & 0x0F) << 4) | (uint8_t)(fnum >> 7));
  moonsound_write_wave_register(OPL_WAVE_F_NUMBER + MOONSOUND_ADPCM_WAVE_CHANNEL,
                                (uint8_t)(((fnum & 0x7F) << 1) | OPL4_TONE_NUMBER_BIT8));   /* RAM tones (384+) always have bit 8 set */
}

/* ------------------------------------------------------------------ */
/* Level (linear 0-255) -> OPL4 total level (0.375 dB steps).         */
/* ------------------------------------------------------------------ */
static void moonsound_adpcm_apply_level(void)
{
  uint8_t v = g_adpcm_level;
  uint8_t tl = 127;

  if (v)
  {
    uint8_t e = 7;
    int16_t att;

    while (!(v & 0x80))
    {
      v <<= 1;
      e--;
    }

    /* 16 steps per halving, mantissa approximates log2 linearly */
    att = (int16_t)16 * (8 - e) - ((v & 0x7F) >> 3);
    if (att < 0) att = 0;
    if (att > 127) att = 127;
    tl = (uint8_t)att;
  }

  moonsound_write_wave_register(OPL_WAVE_LEVEL + MOONSOUND_ADPCM_WAVE_CHANNEL, (uint8_t)((tl << 1) | OPL4_LEVEL_DIRECT_BIT));
}

static void moonsound_adpcm_key_off(void)
{
  moonsound_write_wave_register(OPL_WAVE_MISC + MOONSOUND_ADPCM_WAVE_CHANNEL, 0x00);
}

/* Find the header slot of the current start/stop, 0xFF if it is not in the table */
static uint8_t moonsound_adpcm_find_slot(void)
{
  uint8_t slot;

  for (slot = 0; slot < g_adpcm_slots_used; slot++)
  {
    if (g_adpcm_slot_start[slot] == g_adpcm_start && g_adpcm_slot_stop[slot] == g_adpcm_stop)
    {
      return slot;
    }
  }

  return 0xFF;
}

static void moonsound_adpcm_play(void)
{
  const uint8_t slot = moonsound_adpcm_find_slot();
  uint16_t tone;

  moonsound_adpcm_key_off();

  if (slot == 0xFF)
  {
    return;
  }

  tone = MOONSOUND_ADPCM_FIRST_TONE + slot;

  moonsound_write_wave_register(OPL_WAVE_F_NUMBER + MOONSOUND_ADPCM_WAVE_CHANNEL, (uint8_t)(tone >> 8));
  moonsound_write_wave_register(OPL_WAVE_TONE_NUMBER + MOONSOUND_ADPCM_WAVE_CHANNEL, (uint8_t)(tone & 0xFF));
  OPL4_WAIT_LD

  moonsound_adpcm_apply_pitch();
  moonsound_adpcm_apply_level();

  moonsound_write_wave_register(OPL_WAVE_MISC + MOONSOUND_ADPCM_WAVE_CHANNEL, OPL_KEY_ON);   /* key on, pan centre */
}

static void moonsound_adpcm_write_control(const uint8_t value)
{
  if (value & OPL_ADPCM_RESET_BIT)
  {
    moonsound_adpcm_key_off();
  }

  if (value & MOONSOUND_ADPCM_CTRL_REC)
  {
    /* Memory write mode: data follows through write_adpcm_data */
    moonsound_adpcm_set_write_pos();
  }
  else if ((value & OPL_ADPCM_START_BIT) && !(value & OPL_ADPCM_RESET_BIT))
  {
    moonsound_adpcm_play();
  }
  else if (!(value & OPL_ADPCM_START_BIT))
  {
    moonsound_adpcm_key_off();
  }
}

/* ------------------------------------------------------------------ */
/* ADPCM register write, Y8950 register numbers.                      */
/* Registers without an OPL4 equivalent (0x08, 0x0D/0x0E prescale,    */
/* ...) are ignored. Sample data is not taken through register 0x0F,  */
/* use write_adpcm_data. The repeat bit is not supported.             */
/* ------------------------------------------------------------------ */
void moonsound_write_adpcm(const uint8_t reg, const uint8_t value)
{
  if (!g_msx_devices_availability.moonsound_available)
  {
    return;
  }

  VIS_ADPCM(reg, value);
  switch (reg)
  {
    case OPL_ADPCM_CONTROL:
      moonsound_adpcm_write_control(value);
      break;

    case MOONSOUND_ADPCM_REG_START_LOW:
      g_adpcm_start = (g_adpcm_start & 0xFF00) | value;
      moonsound_adpcm_set_write_pos();
      break;

    case MOONSOUND_ADPCM_REG_START_HIGH:
      g_adpcm_start = (g_adpcm_start & 0x00FF) | ((uint16_t)value << 8);
      moonsound_adpcm_set_write_pos();
      break;

    case MOONSOUND_ADPCM_REG_STOP_LOW:
      g_adpcm_stop = (g_adpcm_stop & 0xFF00) | value;
      break;

    case MOONSOUND_ADPCM_REG_STOP_HIGH:
      g_adpcm_stop = (g_adpcm_stop & 0x00FF) | ((uint16_t)value << 8);
      break;

    case MOONSOUND_ADPCM_REG_DELTA_N_LOW:
      g_adpcm_delta_n = (g_adpcm_delta_n & 0xFF00) | value;
      moonsound_adpcm_apply_pitch();
      break;

    case MOONSOUND_ADPCM_REG_DELTA_N_HIGH:
      g_adpcm_delta_n = (g_adpcm_delta_n & 0x00FF) | ((uint16_t)value << 8);
      moonsound_adpcm_apply_pitch();
      break;

    case MOONSOUND_ADPCM_REG_LEVEL:
      g_adpcm_level = value;
      moonsound_adpcm_apply_level();
      break;

    default:
      break;
  }
}

/* ------------------------------------------------------------------ */
/* SID to OPL conversion routine place holders.                       */
/* ------------------------------------------------------------------ */

/* Only needed if something in page 0 ever writes a SID register.
   During normal playback the player already has its pages mapped,
   so it can call the real functions directly. */
void moonsound_write_sid_register_stub(const uint8_t reg, const uint8_t value)
{
  VIS_SID(reg, value);
  page_mapping_restore_application_pages();
  moonsound_write_sid_register(reg, value);
  page_mapping_activate_player_pages();
}

uint8_t moonsound_read_sid_register_stub(const uint8_t reg)
{
  page_mapping_restore_application_pages();
  uint8_t v = moonsound_read_sid_register(reg);
  page_mapping_activate_player_pages();
  return v;
}