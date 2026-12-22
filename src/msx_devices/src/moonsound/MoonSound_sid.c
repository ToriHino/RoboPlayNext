/*
 * MoonSound_sid.c - SID register backend for MoonSound (OPL4)
 *
 * Adapted from RoboSID's conversion tables and logic:
 *
 *   SID voice 1..3  -> OPL FM channels 0..2 (plus optional detuned copies)
 *   SID voice 4..6  -> OPL FM channels 4..6 (one-based) when a second SID
 *                      bank is used; detuned layers are disabled in that mode
 *   waveform bits   -> index into a 16-entry 2-op patch table (SidWave style)
 *   noise           -> same FM path with a fixed noise F-number (no wave-ROM drums)
 *   frequency       -> RoboSID ConvTable formula (index = freq/17), retuned for the
 *                      44.1 kHz OPL4 FM clock (see SID_TUNE_44100)
 *   gate + ADSR     -> key on/off + AR/DR/SL/RR via RoboSID-style tables
 *   pulse width     -> modulator TL (brightness) when a pulse wave is selected
 *   filter (LP)     -> extra modulator attenuation driven by cutoff (additive
 *                      patches: half that amount on the carrier instead)
 *   master volume   -> carrier total level; volume 0 = voices keyed off
 *
 * Not emulated: ring mod, sync, test bit, band/high-pass, resonance,
 * voice-3-off, and the OSC3/ENV3 read-back (reads return 0).
 */

#pragma codeseg CODE_PAGE_1

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "msx_devices_availability.h"
#include "opl.h"
#include "moonsound/MoonSound.h"
#include "MoonSound_internal.h"

/* ---- configuration ---------------------------------------------------- */

/* 1 = one FM channel per SID voice, 2 = second slightly detuned channel
 * (RoboSID "chorus"). Max 3 (9 FM channels). */
#define SID_FM_LAYERS 2
/* Layers are panned layer0 = left, layer1 = right (layer2, if any, centre),
 * as RoboSID does with its two register arrays, so no level compensation is
 * needed.  Raise this if you ever pan the layers to the same position
 * (8 steps = 6 dB for two coherent voices). */
#define SID_FM_LAYER_TL 0
/* Detune of the extra layers, applied in the F-number domain:
 * fnum2 = fnum + (fnum >> 8) + SID_FM_DETUNE   (about 5..10 cents) */
#define SID_FM_DETUNE 1

/* Additive patches (fb_conn bit 0 set: waves 1, 2, 5, 6) output the modulator
 * directly, so raising its TL only makes the voice quieter instead of darker.
 *   1 = on those patches, apply half of the filter attenuation to the carrier
 *   0 = ignore the filter on those patches */
#define SID_FILTER_ADD_LEVEL 1

/* 1 = the first register write after moonsound_sid_silence() resumes playback
 *     (restores key-on of held gates).  0 = only moonsound_sid_resume() or
 *     moonsound_sid_reset() does. */
#define SID_SILENCE_AUTO_RESUME 1

/* Tuning.  RoboSID's ConvTable assumes a 49716 Hz FM sample rate.  Compensating
 * for a 44100 Hz OPL4 FM clock (205 cents sharper) was tried and sounded too
 * high on real hardware, so the original table values are the default.
 *   0 = original RoboSID values (F-number = SID freq * 1.2386)   <- default
 *   1 = experimental 44100 Hz compensation (F-number = SID freq * 1.3963)
 * The noise F-number is the same in both cases. */
#define SID_TUNE_44100 0

/* Noise: fixed pitch, same F-number/block RoboSID gets for index 3333. */
#define SID_NOISE_FNUM  549u
#define SID_NOISE_BLOCK 7u

/* Multiply by the constant above with shifts and adds only (no 16x16 multiply
 * or 32-bit maths, no /17).  Error of the constant itself is below 0.5 cent.
 * SID_PRESHIFT_LIMIT keeps every intermediate sum below 65536. */
#if SID_TUNE_44100
#define SID_SCALE(f)                                                                               \
  ((uint16_t) ((f) + ((f) >> 1) - ((f) >> 3) + ((f) >> 5) - ((f) >> 7) - ((f) >> 9))) /* x1.39648  \
                                                                                       */
#define SID_PRESHIFT_LIMIT 43000u
#else
#define SID_SCALE(f)       ((uint16_t) ((f) + ((f) >> 2) - ((f) >> 6) + ((f) >> 8))) /* x1.2383 */
#define SID_PRESHIFT_LIMIT 52000u
#endif

/* SID frequency register -> OPL F-number (10 bit) + block (0..7).
 * Same result as RoboSID's ConvTable lookup but with full resolution
 * (the table is indexed with freq/17, i.e. quantised in steps of 17). */
static void sid_freq_to_fnum(uint16_t f, uint16_t *fnum, uint8_t *block)
{
  uint8_t  b = 0;
  uint16_t p;

  while (f > SID_PRESHIFT_LIMIT) /* only for the top octave, keeps 15 bits */
  {
    f >>= 1;
    b++;
  }
  p = SID_SCALE(f);
  while (p > 0x3FFu && b < 7)
  {
    p = (uint16_t) ((p + 1u) >> 1); /* round, as ConvTable does at octave boundaries */
    b++;
  }
  if (p > 0x3FFu) p = 0x3FFu;
  *fnum  = p;
  *block = b;
}

/* Detune an F-number/block pair slightly sharp (chorus layers). */
static void sid_detune(uint16_t *fnum, uint8_t *block)
{
  uint16_t f = *fnum;

  if (f == 0) return;
  f = (uint16_t) (f + (f >> 8) + SID_FM_DETUNE);
  if (f > 0x3FFu)
  {
    if (*block < 7)
    {
      f = (uint16_t) ((f + 1u) >> 1);
      (*block)++;
    }
    else
      f = 0x3FFu;
  }
  *fnum = f;
}

/* ---- SID register map (subset) ----------------------------------------- */

#define SID_REGS        0x19
#define SID_R_CUTOFF_HI 0x16
#define SID_R_RES_ROUTE 0x17
#define SID_R_MODE_VOL  0x18

#define SID_VBASE(v)  ((uint8_t) ((v) * 7))
#define SID_R_FREQ_LO 0
#define SID_R_FREQ_HI 1
#define SID_R_PW_LO   2
#define SID_R_PW_HI   3
#define SID_R_CONTROL 4
#define SID_R_AD      5
#define SID_R_SR      6

/* ---- OPL FM register map ------------------------------------------------ */

#define FM_REG_TEST_WSE  0x01
#define FM_REG_MULT      0x20
#define FM_REG_TL        0x40
#define FM_REG_AR_DR     0x60
#define FM_REG_SL_RR     0x80
#define FM_REG_FNUM_LO   0xA0
#define FM_REG_KEY_BLOCK 0xB0
#define FM_REG_RHYTHM    0xBD
#define FM_REG_FB_CONN   0xC0
#define FM_REG_WAVE      0xE0

#define FM_EG_SUSTAIN 0x20
#define FM_KEY_ON     0x20
#define FM_PAN_LEFT   0x10
#define FM_PAN_RIGHT  0x20
#define FM_PAN_BOTH   0x30

/* Pan of FM layer: 0 = left, 1 = right, others (and single layer) = centre.
 * A table instead of a constant-folded condition keeps SDCC quiet (warning 110). */
#if SID_FM_LAYERS > 1
static const uint8_t g_layer_pan[3] = {FM_PAN_LEFT, FM_PAN_RIGHT, FM_PAN_BOTH};
#else
static const uint8_t g_layer_pan[3] = {FM_PAN_BOTH, FM_PAN_BOTH, FM_PAN_BOTH};
#endif
#define SID_LAYER_PAN(layer) g_layer_pan[layer]

/* Pulse family: any waveform with the pulse bit, noise combinations included
 * (RoboSID normalises every wave with bit 2 set to "4" for PWM). */
#define SID_WAVE_HAS_PULSE(w) (((w) & 0x04) != 0)

/* ---- RoboSID-style patch table ------------------------------------------ */
/*
 * One entry per possible combination of the four waveform bits
 * (control >> 4).  Layout mirrors SidWave in convtable.asm:
 *
 *   mod_misc, mod_tl, mod_wave,
 *   car_misc, car_tl, car_wave,
 *   fb_conn
 *   mod_use_ad / mod_ad : if set, modulator AR/DR is the fixed byte (0xF0),
 *                         otherwise both operators follow the SID ADSR.
 *   Sustain/release always follow the SID, on both operators.
 *
 * Index 0 = no waveform (channel off).
 * Index 4 = pure pulse (also used as the canonical "pulse" flag).
 * Indices 8..15 contain the noise combinations; they all share a
 * high-frequency noise-like patch and ignore the real SID frequency.
 */
typedef struct
{
  uint8_t mod_misc; /* MULT + EG type bits for modulator */
  uint8_t mod_tl;
  uint8_t mod_wave;
  uint8_t car_misc;
  uint8_t car_tl;
  uint8_t car_wave;
  uint8_t fb_conn;    /* feedback << 1 | connection */
  uint8_t mod_use_ad; /* 1 = modulator AR/DR comes from mod_ad, not the SID */
  uint8_t mod_ad;     /* fixed AR/DR byte (RoboSID op1_ad), only if mod_use_ad */
  uint8_t car_use_ad;
  uint8_t car_ad;
} SID_FM_PATCH;

/* SidWave: useadsr=1 only replaces that operator's AR/DR (usually 0xF0).
 * Sustain/release always come from the SID. Carrier useadsr is 0 for every wave. */
static const SID_FM_PATCH g_sid_wave[16] = {
    /* 0  none / off */ {0x21, 0x3F, 0, 0x21, 0x3F, 0, 0x00, 0, 0x00, 0, 0x00},
    /* 1  triangle  */ {0x21, 0x00, 4, 0x21, 0x00, 0, 0x07, 0, 0xF0, 0, 0xF0},
    /* 2  saw       */ {0x21, 0x00, 0, 0x21, 0x00, 7, 0x09, 0, 0xF0, 0, 0xF0},
    /* 3  tri+saw   */ {0x23, 0x16, 1, 0x22, 0x00, 3, 0x08, 1, 0xF0, 0, 0xF0},
    /* 4  pulse     */ {0x21, 0x3F, 5, 0x21, 0x00, 6, 0x00, 1, 0xF0, 0, 0xF0},
    /* 5  pulse+tri */ {0x21, 0x00, 6, 0x21, 0x00, 7, 0x05, 0, 0xF0, 0, 0xF0},
    /* 6  pulse+saw */ {0x21, 0x00, 3, 0x21, 0x04, 6, 0x0B, 0, 0xF0, 0, 0xF0},
    /* 7  p+t+s     */ {0x23, 0x12, 1, 0x22, 0x00, 4, 0x06, 1, 0xF0, 0, 0xF0},
    /* 8  noise     */ {0xE5, 0x00, 2, 0x21, 0x00, 2, 0x0E, 1, 0xF0, 0, 0xF0},
    /* 9  n+tri     */ {0x2F, 0x01, 2, 0x21, 0x00, 0, 0x0E, 1, 0xF0, 0, 0xF0},
    /* 10 n+saw     */ {0x2F, 0x00, 2, 0x21, 0x00, 7, 0x0E, 1, 0xF0, 0, 0xF0},
    /* 11 n+t+s     */ {0x2F, 0x00, 2, 0x00, 0x00, 3, 0x0E, 1, 0xF0, 0, 0xF0},
    /* 12 n+pulse   */ {0xEF, 0x00, 5, 0x21, 0x00, 6, 0x0E, 1, 0xF0, 0, 0xF0},
    /* 13 n+p+t     */ {0x2F, 0x00, 4, 0x21, 0x00, 7, 0x0E, 1, 0xF0, 0, 0xF0},
    /* 14 n+p+s     */ {0x2F, 0x07, 4, 0x21, 0x07, 7, 0x0E, 1, 0xF0, 0, 0xF0},
    /* 15 n+p+t+s   */ {0x2F, 0x00, 7, 0x21, 0x0A, 6, 0x0E, 1, 0xF0, 0, 0xF0}};

/* Operator offsets of FM channels 0..8 (modulator; carrier = +3) */
static const uint8_t g_op_off[9] = {0, 1, 2, 8, 9, 10, 16, 17, 18};

/* RoboSID SidADSR tables (AR/DR and SL/RR) */
static const uint8_t g_ar_tab[16] = {0xF0, 0xF0, 0xE0, 0xD0, 0xB0, 0xA0, 0x90, 0x80,
                                     0x70, 0x60, 0x50, 0x40, 0x30, 0x20, 0x10, 0x10};
static const uint8_t g_dr_tab[16] = {0x0E, 0x0D, 0x0C, 0x0B, 0x0A, 0x09, 0x08, 0x07,
                                     0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x01, 0x01};
static const uint8_t g_sl_tab[16] = {0xF0, 0x70, 0x40, 0x20, 0x10, 0x10, 0x00, 0x00,
                                     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
static const uint8_t g_rr_tab[16] = {0x0E, 0x0D, 0x0C, 0x0B, 0x0A, 0x09, 0x08, 0x07,
                                     0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x01, 0x01};

/* SID master volume (0..15) -> OPL total level (0.75 dB steps) */
static const uint8_t g_vol_tl[16] = {63, 31, 23, 19, 15, 13, 11, 9, 7, 6, 5, 4, 3, 2, 1, 0};

/* ---- state -------------------------------------------------------------- */

typedef struct
{
  uint8_t  sid[SID_REGS];
  uint8_t  wave[3]; /* current waveform index 0..15 (control>>4) */
  bool     gate[3];
  uint16_t fnum[3];
  uint8_t  block[3];
  uint8_t  mod_tl[3]; /* last modulator TL, 0xFF = unknown */
  uint8_t  car_tl[3];
} SID_STATE;

static SID_STATE  g_sid_state[2];
static SID_STATE *g_active_state = &g_sid_state[0];
static uint8_t    g_active_bank;
static bool       g_dual_sid;
static bool       g_silenced; /* set by moonsound_sid_silence(), gate state is kept */

#define g_sid            (g_active_state->sid)
#define g_wave           (g_active_state->wave)
#define g_gate           (g_active_state->gate)
#define g_fnum           (g_active_state->fnum)
#define g_block          (g_active_state->block)
#define g_mod_tl         (g_active_state->mod_tl)
#define g_car_tl         (g_active_state->car_tl)
#define SID_MASTER_VOL() (g_sid[SID_R_MODE_VOL] & 0x0F)

static void fm(const uint8_t reg, const uint8_t value)
{
  moonsound_write_fm_register_array_0(reg, value);
}

static uint8_t sid_active_layers(void)
{
  return g_dual_sid ? 1 : SID_FM_LAYERS;
}

static uint8_t sid_layer_pan(const uint8_t layer)
{
  return g_dual_sid ? FM_PAN_BOTH : SID_LAYER_PAN(layer);
}

static void sid_activate_bank(const uint8_t bank)
{
  g_active_bank  = bank;
  g_active_state = &g_sid_state[bank];
}

/* ---- patch / envelope / level / timbre ---------------------------------- */

static void sid_load_patch(const uint8_t v)
{
  const SID_FM_PATCH *p = &g_sid_wave[g_wave[v]];
  uint8_t             layer;
  uint8_t             ch = (uint8_t) (v + (g_active_bank * 3));

  for (layer = 0; layer < sid_active_layers(); layer++, ch = (uint8_t) (ch + 3))
  {
    const uint8_t m = g_op_off[ch];
    const uint8_t c = (uint8_t) (m + 3);

    fm(FM_REG_MULT + m, p->mod_misc);
    fm(FM_REG_MULT + c, p->car_misc);
    fm(FM_REG_WAVE + m, p->mod_wave);
    fm(FM_REG_WAVE + c, p->car_wave);
    fm(FM_REG_FB_CONN + ch, (uint8_t) (p->fb_conn | sid_layer_pan(layer)));
  }
  g_mod_tl[v] = 0xFF;
  g_car_tl[v] = 0xFF;
}

static void sid_update_envelope(const uint8_t v)
{
  const SID_FM_PATCH *p  = &g_sid_wave[g_wave[v]];
  const uint8_t       ad = g_sid[SID_VBASE(v) + SID_R_AD];
  const uint8_t       sr = g_sid[SID_VBASE(v) + SID_R_SR];
  /* SidADSR_0/1 and SidADSR_2/3. High and low nibbles do not overlap, so OR == ADD. */
  const uint8_t ar_dr  = (uint8_t) (g_ar_tab[ad >> 4] | g_dr_tab[ad & 0x0F]);
  const uint8_t sl_rr  = (uint8_t) (g_sl_tab[sr >> 4] | g_rr_tab[sr & 0x0F]);
  const uint8_t mod_ar = p->mod_use_ad ? p->mod_ad : ar_dr;
  const uint8_t car_ar = p->car_use_ad ? p->car_ad : ar_dr;
  uint8_t       layer;
  uint8_t       ch = (uint8_t) (v + (g_active_bank * 3));

  for (layer = 0; layer < sid_active_layers(); layer++, ch = (uint8_t) (ch + 3))
  {
    const uint8_t m = g_op_off[ch];
    const uint8_t c = (uint8_t) (m + 3);
    fm(FM_REG_AR_DR + m, mod_ar);
    fm(FM_REG_AR_DR + c, car_ar);
    fm(FM_REG_SL_RR + m, sl_rr);
    fm(FM_REG_SL_RR + c, sl_rr);
  }
}

/* LP filter: attenuation steps (0..31) derived from the cutoff for voices
 * routed through the filter, 0 otherwise. */
static uint8_t sid_filter_att(const uint8_t v)
{
  if ((g_sid[SID_R_RES_ROUTE] & (1 << v)) && (g_sid[SID_R_MODE_VOL] & 0x10))
    return (uint8_t) ((255 - g_sid[SID_R_CUTOFF_HI]) >> 3);
  return 0;
}

static void sid_update_level(const uint8_t v)
{
  const SID_FM_PATCH *p = &g_sid_wave[g_wave[v]];
  uint16_t            tl;
  uint8_t             layer;
  uint8_t             ch = (uint8_t) (v + (g_active_bank * 3));

  if (g_wave[v] == 0) return; /* no waveform */

  tl = (uint16_t) p->car_tl + g_vol_tl[SID_MASTER_VOL()];
#if SID_FM_LAYERS > 1
  tl += SID_FM_LAYER_TL;
#endif
#if SID_FILTER_ADD_LEVEL
  if (p->fb_conn & 0x01) /* additive: modulator TL would only change level */
    tl += (uint16_t) (sid_filter_att(v) >> 1);
#endif
  if (tl > 63) tl = 63;
  if ((uint8_t) tl == g_car_tl[v]) return;
  g_car_tl[v] = (uint8_t) tl;

  for (layer = 0; layer < sid_active_layers(); layer++, ch = (uint8_t) (ch + 3))
    fm((uint8_t) (FM_REG_TL + g_op_off[ch] + 3), (uint8_t) tl);
}

/*
 * Modulator level = brightness.
 * Pulse family (any wave with the pulse bit, as in RoboSID):
 *   narrow pulse (pulse width near 0 or 100 %) -> brighter (low TL),
 *   50 % square -> darker (TL 48).
 * Low-pass filtered voices: lower cutoff -> darker (FM-connection patches).
 */
static void sid_update_timbre(const uint8_t v)
{
  const SID_FM_PATCH *p = &g_sid_wave[g_wave[v]];
  uint8_t             tl;
  uint8_t             layer;
  uint8_t             ch = (uint8_t) (v + (g_active_bank * 3));

  if (g_wave[v] == 0) return;

  tl = p->mod_tl;

  /* RoboSID applies pulse-width modulation whenever its normalised wave
   * is "pulse", i.e. for every waveform with bit 2 set (4..7 and 12..15). */
  if (SID_WAVE_HAS_PULSE(g_wave[v]))
  {
    const uint16_t w = (uint16_t) (((uint16_t) (g_sid[SID_VBASE(v) + SID_R_PW_HI] & 0x0F) << 8) |
                                   g_sid[SID_VBASE(v) + SID_R_PW_LO]);
    /* RoboSID: d = distance from the nearest edge (0..2048), i.e. min(pw, 4096 - pw).
     * (d << 1) then take the high byte + 32 -> TL 32 (narrow) .. 48 (square). */
    const uint16_t d = (w <= 2048) ? w : (uint16_t) (4096u - w);
    tl               = (uint8_t) (32 + (d >> 7));
    if (tl > 63) tl = 63;
  }

  /* Filter: darker = more modulator attenuation.  Only meaningful when the
   * modulator feeds the carrier (FM connection); additive patches are handled
   * in sid_update_level(). */
  if (!(p->fb_conn & 0x01))
  {
    tl += sid_filter_att(v);
    if (tl > 63) tl = 63;
  }

  if (tl == g_mod_tl[v]) return;
  g_mod_tl[v] = tl;

  for (layer = 0; layer < sid_active_layers(); layer++, ch = (uint8_t) (ch + 3))
    fm((uint8_t) (FM_REG_TL + g_op_off[ch]), tl);
}

/* ---- pitch and key ------------------------------------------------------ */

/* Noise uses a fixed F-number.  Extra layers are detuned in the F-number
 * domain (RoboSID's (freq+2)/17 only changes the index for ~12 % of frequency
 * values, so it is almost never audible).  Voices are keyed off while the SID
 * master volume is 0 (OPL TL 63 is only about -47 dB) or after silence(). */
static void sid_update_pitch(const uint8_t v)
{
  const uint8_t key =
      (g_gate[v] && g_wave[v] != 0 && SID_MASTER_VOL() != 0 && !g_silenced) ? FM_KEY_ON : 0;
  const uint16_t sid_f = (uint16_t) (((uint16_t) g_sid[SID_VBASE(v) + SID_R_FREQ_HI] << 8) |
                                     g_sid[SID_VBASE(v) + SID_R_FREQ_LO]);
  const bool     noise = (g_wave[v] & 0x08) != 0;
  uint16_t       fnum, fnum2;
  uint8_t        block, block2;
  uint8_t        layer;
  uint8_t        ch = (uint8_t) (v + (g_active_bank * 3));

  if (noise)
  {
    fnum  = SID_NOISE_FNUM;
    block = SID_NOISE_BLOCK;
  }
  else
    sid_freq_to_fnum(sid_f, &fnum, &block);

  g_fnum[v]  = fnum;
  g_block[v] = block;

  fnum2  = fnum;
  block2 = block;
#if SID_FM_LAYERS > 1
  if (!noise) sid_detune(&fnum2, &block2);
#endif

  for (layer = 0; layer < sid_active_layers(); layer++, ch = (uint8_t) (ch + 3))
  {
    const uint16_t f = (layer == 0) ? fnum : fnum2;
    const uint8_t  b = (layer == 0) ? block : block2;
    fm(FM_REG_FNUM_LO + ch, (uint8_t) f);
    fm(FM_REG_KEY_BLOCK + ch, (uint8_t) (key | (b << 2) | (uint8_t) (f >> 8)));
  }
}

/* ---- control register (waveform + gate) --------------------------------- */

static void sid_set_wave(const uint8_t v, const uint8_t wave)
{
  if (wave == g_wave[v]) return;
  g_wave[v] = wave;

  if (wave != 0)
  {
    sid_load_patch(v);
    sid_update_envelope(v);
    sid_update_level(v);
    sid_update_timbre(v);
  }
  sid_update_pitch(v); /* also refreshes key-on state */
}

static void sid_update_control(const uint8_t v)
{
  const uint8_t ctl  = g_sid[SID_VBASE(v) + SID_R_CONTROL];
  const bool    gate = (ctl & 0x01) != 0;
  const uint8_t wave = (uint8_t) (ctl >> 4); /* 0..15 */

  const bool gate_changed = (gate != g_gate[v]);

  g_gate[v] = gate; /* set first so a wave change keys on in one go */

  if (wave != g_wave[v])
    sid_set_wave(v, wave); /* loads patch, then writes pitch + key */
  else if (gate_changed)
    sid_update_pitch(v); /* key on/off is written together with F-num */
}

/* ---- public interface --------------------------------------------------- */

static void sid_keys_off(void)
{
  uint8_t ch;

  for (ch = 0; ch < 3 * SID_FM_LAYERS; ch++)
    fm(FM_REG_KEY_BLOCK + ch, 0);
}

static void sid_render_bank(const uint8_t bank)
{
  uint8_t v;

  sid_activate_bank(bank);
  for (v = 0; v < 3; v++)
  {
    sid_load_patch(v);
    sid_update_envelope(v);
    sid_update_level(v);
    sid_update_timbre(v);
    sid_update_pitch(v);
  }
}

static void sid_enable_dual_sid(void)
{
  g_dual_sid = true;
  sid_render_bank(0);
  sid_render_bank(1);
}

/* Mute all voices (stop / pause).  The SID register and gate state is kept, so
 * a held gate comes back on resume; register writes keep being tracked. */
void moonsound_sid_silence(void)
{
  if (!g_msx_devices_availability.moonsound_available) return;

  sid_keys_off();
  g_silenced = true;
}

/* Undo moonsound_sid_silence(): rewrite F-number/key for all voices from the
 * tracked SID state.  Called automatically on the first register write after
 * silence() when SID_SILENCE_AUTO_RESUME is 1. */
void moonsound_sid_resume(void)
{
  uint8_t bank;
  uint8_t v;

  if (!g_msx_devices_availability.moonsound_available) return;
  if (!g_silenced) return;

  g_silenced = false;
  for (bank = 0; bank <= (g_dual_sid ? 1 : 0); bank++)
  {
    sid_activate_bank(bank);
    for (v = 0; v < 3; v++)
      sid_update_pitch(v);
  }
}

void moonsound_sid_reset(void)
{
  uint8_t bank;
  uint8_t v;

  if (!g_msx_devices_availability.moonsound_available) return;

  memset(g_sid_state, 0, sizeof(g_sid_state));
  for (bank = 0; bank < 2; bank++)
  {
    memset(g_sid_state[bank].mod_tl, 0xFF, sizeof(g_sid_state[bank].mod_tl));
    memset(g_sid_state[bank].car_tl, 0xFF, sizeof(g_sid_state[bank].car_tl));
  }
  g_dual_sid = false;
  sid_activate_bank(0);

  moonsound_set_opl_mode(OPL_MODE_OPL4);
  moonsound_write_register_array_0_internal(FM_REG_TEST_WSE, 0x20); /* waveform select enable */
  fm(FM_REG_RHYTHM, 0x00);

  g_silenced = false;
  sid_keys_off();

  for (v = 0; v < 3; v++)
  {
    g_wave[v] = 0;
    sid_load_patch(v);
    sid_update_envelope(v);
    sid_update_level(v);
    sid_update_timbre(v);
    sid_update_pitch(v);
  }
}

static void sid_write_register(const uint8_t reg, const uint8_t value)
{
  uint8_t v = 0;
  uint8_t r = reg;
  uint8_t old;

  if (reg >= SID_REGS) return;
  old = g_sid[reg];
  if (old == value) return;
  g_sid[reg] = value;

  if (reg < 21)
  {
    if (r >= 14)
    {
      v = 2;
      r -= 14;
    }
    else if (r >= 7)
    {
      v = 1;
      r -= 7;
    }

    switch (r)
    {
    case SID_R_FREQ_LO:
    case SID_R_FREQ_HI:
      sid_update_pitch(v);
      break;
    case SID_R_PW_LO:
    case SID_R_PW_HI:
      if (SID_WAVE_HAS_PULSE(g_wave[v])) /* pulse family */
        sid_update_timbre(v);
      break;
    case SID_R_CONTROL:
      sid_update_control(v);
      break;
    case SID_R_AD:
    case SID_R_SR:
      sid_update_envelope(v);
      break;
    default:
      break;
    }
    return;
  }

  switch (reg)
  {
  case 0x15: /* cutoff lo – ignored */
    break;
  case SID_R_CUTOFF_HI:
  case SID_R_RES_ROUTE:
    for (v = 0; v < 3; v++)
    {
      sid_update_timbre(v);
      sid_update_level(v); /* additive patches take the filter on the carrier */
    }
    break;
  case SID_R_MODE_VOL:
  {
    /* volume 0 <-> non-zero changes the key state of every voice */
    const bool zero_changed = ((old & 0x0F) == 0) != ((value & 0x0F) == 0);

    for (v = 0; v < 3; v++)
    {
      sid_update_level(v);
      sid_update_timbre(v);
      if (zero_changed) sid_update_pitch(v);
    }
    break;
  }
  default:
    break;
  }
}

void moonsound_write_sid_register(const uint8_t reg, const uint8_t value)
{
  uint8_t bank;
  uint8_t sid_reg;

  if (reg < SID_REGS)
  {
    bank    = 0;
    sid_reg = reg;
  }
  else if (reg >= 0x20 && reg < 0x20 + SID_REGS)
  {
    bank    = 1;
    sid_reg = (uint8_t) (reg - 0x20);
    if (!g_dual_sid) sid_enable_dual_sid();
  }
  else
  {
    return;
  }

  sid_activate_bank(bank);

  /* While silenced the write is tracked without keying on; resume afterwards
   * so the final register state decides which voices come back. */
  sid_write_register(sid_reg, value);
#if SID_SILENCE_AUTO_RESUME
  if (g_silenced) moonsound_sid_resume();
#endif
}

uint8_t moonsound_read_sid_register(const uint8_t reg)
{
  (void) reg;
  return 0;
}