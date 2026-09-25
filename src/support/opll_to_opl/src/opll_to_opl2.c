/*
 * opll_to_opl2.c
 *
 * YM2413 (OPLL) -> YM3812 (OPL2) register write translator.
 *
 * The YM2413 has 9 melodic channels (plus rhythm) and uses 2-operator FM
 * identical in math to OPL2, but exposes only preset patches (+ 1 user patch)
 * and a very compressed register map.  The YM3812 is fully programmable.
 *
 * Strategy
 * --------
 *  - We keep a soft-copy of the current OPLL state so we can expand the
 *    compressed registers into full OPL2 equivalents at any time.
 *  - On every OPLL register write we update the soft-copy, re-expand the
 *    affected channel/operator and emit one or more OPL2 writes via a
 *    user-supplied callback.
 *
 * Limitations / approximations
 * ----------------------------
 *  - The OPLL rhythm mode maps to OPL2 rhythm mode; the drum instrument
 *    patches are taken from the OPLL ROM values (Yamaha datasheet Appendix).
 *  - OPLL has no 4-op, no tremolo depth / vibrato depth global flags —
 *    OPL2 defaults (AM depth = 1, VIB depth = 0) are used.
 *  - OPLL DC (sustain-level) is 3 bits; OPL2 SL is 4 bits — we shift left.
 *  - OPLL has one user-patch (registers 0x00-0x07); all channels that select
 *    instrument 0 share it.
 *
 * Usage
 * -----
 *  1. Call opll_to_opl2_init() once.
 *  2. Replace every YM2413_write(reg, val) with opll_to_opl2_write(reg, val).
 *  3. Implement opl2_write_cb() to physically poke your OPL2 hardware/emu.
 */

#include <stdint.h>
#include <string.h>

#include "../include/opll_to_opl2.h"

/* =========================================================================
 * User-supplied callback – write one register to the physical OPL2
 * ========================================================================= */
void (*opl2_write_cb)(const uint8_t reg, const uint8_t val);

/* =========================================================================
 * OPLL instrument ROM  (18 instruments, each 8 bytes)
 *
 * Layout per instrument (bytes 0-7):
 *   [0] Modulator: AM|VIB|EG|KSR | MULTI[3:0]
 *   [1] Carrier:   AM|VIB|EG|KSR | MULTI[3:0]
 *   [2] Modulator: KSL[1:0] | TL[5:0]
 *   [3] Carrier:   KSL[1:0] | DC | DM | (unused) | FB[2:0]
 *       Note: DC = carrier sustain, DM = modulator sustain (OPLL encoding)
 *             FB is feedback for the modulator
 *   [4] Modulator: AR[3:0] | DR[3:0]
 *   [5] Carrier:   AR[3:0] | DR[3:0]
 *   [6] Modulator: SL[3:0] | RR[3:0]   (OPLL SL is 3 bits, stored in [3:1])
 *   [7] Carrier:   SL[3:0] | RR[3:0]
 *
 * Source: Yamaha YM2413 application manual + MAME ym2413.cpp ROM dump.
 * ========================================================================= */
static const uint8_t opll_instrument_rom[16][8] = {
    /* 00 – user patch (placeholder, overwritten by reg 0x00-0x07) */
    { 0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00 },
    /* 01 – Violin */
    { 0x71,0x61,0x1E,0x17,0xD0,0x78,0x00,0x17 },
    /* 02 – Guitar */
    { 0x13,0x41,0x16,0x0E,0xFD,0xF4,0x23,0x23 },
    /* 03 – Piano */
    { 0x13,0x01,0x99,0x00,0xFD,0xF4,0x11,0x23 },
    /* 04 – Flute */
    { 0x31,0x61,0x1B,0x06,0x60,0x64,0x70,0x17 },
    /* 05 – Clarinet */
    { 0x22,0x21,0x1E,0x06,0xF0,0x76,0x00,0x28 },
    /* 06 – Oboe */
    { 0x31,0x22,0x16,0x05,0x90,0x7C,0x00,0x22 },
    /* 07 – Trumpet */
    { 0x21,0x61,0x1D,0x07,0x82,0x80,0x17,0x17 },
    /* 08 – Organ */
    { 0x23,0x21,0x2D,0x16,0x90,0x90,0x00,0x07 },
    /* 09 – Horn */
    { 0x21,0x21,0x1B,0x06,0x64,0x65,0x10,0x17 },
    /* 0A – Synthesizer */
    { 0x21,0x21,0x0B,0x1A,0x85,0xA0,0x70,0x07 },
    /* 0B – Harpsichord */
    { 0x23,0x01,0x83,0x10,0xFF,0xB4,0x10,0xF4 },
    /* 0C – Vibraphone */
    { 0x97,0xC1,0x20,0x07,0xFF,0xF4,0x22,0x22 },
    /* 0D – Synthesizer bass */
    { 0x61,0x00,0x0C,0x05,0xC2,0xF6,0x40,0x44 },
    /* 0E – Acoustic bass */
    { 0x01,0x01,0x55,0x03,0xC9,0x95,0x03,0x02 },
    /* 0F – Electric guitar */
    { 0x61,0x41,0x89,0x03,0xF1,0xE4,0x40,0x13 },
};

/*
 * Rhythm instrument patches – verified from YM2413B die shot analysis.
 * Source: https://siliconpr0n.org/archive/doku.php?id=vendor:yamaha:opl2
 *         (NukeYKT hardware dump, cross-checked against fhb013 die photo)
 *
 * The OPLL ROM stores 3 rhythm patch records, each covering a pair of
 * operators shared across the 3 rhythm channels:
 *
 *   Record 0 → BD  : both operators of ch6
 *   Record 1 → HH+SD : modulator = HH (ch7 mod), carrier = SD (ch7 car)
 *   Record 2 → TT+TC : modulator = TT (ch8 mod), carrier = TC (ch8 car)
 *
 * Byte layout per record (same as melodic instrument patch):
 *   [0] Modulator: AM|VIB|EG|KSR|MULTI
 *   [1] Carrier:   AM|VIB|EG|KSR|MULTI
 *   [2] Modulator: KSL|TL
 *   [3] Carrier:   KSL|DC|DM|FB   (FB unused / 0 for rhythm)
 *   [4] Modulator: AR|DR
 *   [5] Carrier:   AR|DR
 *   [6] Modulator: SL|RR
 *   [7] Carrier:   SL|RR
 */
static const uint8_t opll_rhythm_patches[3][8] = {
    /* BD  – ch6 mod + ch6 car */
    { 0x01,0x01,0x18,0x0F,0xDF,0xF8,0x6A,0x6D },
    /* HH (mod) + SD (car) – ch7 */
    { 0x01,0x01,0x00,0x00,0xC8,0xD8,0xA7,0x68 },
    /* TT (mod) + TC (car) – ch8 */
    { 0x05,0x01,0x00,0x00,0xF8,0xAA,0x59,0x55 },
};

/* =========================================================================
 * OPL2 operator register offsets per channel
 *
 * OPL2 channels 0-8 map operators as follows:
 *   Modulator cell offset:  { 0,1,2,  8,9,10,  16,17,18 }
 *   Carrier   cell offset:  { 3,4,5, 11,12,13,  19,20,21 }
 * ========================================================================= */
static const uint8_t opl2_mod_cell[9] = { 0, 1, 2, 8, 9,10,16,17,18 };
static const uint8_t opl2_car_cell[9] = { 3, 4, 5,11,12,13,19,20,21 };

/* =========================================================================
 * Soft-copy of OPLL state
 * ========================================================================= */
typedef struct {
    uint8_t user_patch[8];       /* registers 0x00-0x07                      */
    uint8_t tone[9];             /* reg 0x10-0x18: F-number low 8 bits        */
    uint8_t ctrl[9];             /* reg 0x20-0x28: sustain|key|block|fnum_hi  */
    uint8_t vol[9];              /* reg 0x30-0x38: instrument|volume           */
    uint8_t rhythm_ctrl;         /* reg 0x0E: rhythm enable + drum triggers   */
    uint8_t test;                /* reg 0x0F: test register (ignored)         */
} OPLLState;

static OPLLState opll;

/* =========================================================================
 * Helpers: emit OPL2 operator registers for one channel
 * ========================================================================= */

/* Map OPLL 3-bit sustain flag + 4-bit RR to OPL2 SL/RR byte.
   OPLL: if EG=1 (sustain mode), RR from patch is used but SL acts as
   a level held until key-off; then release is a fixed rate.
   We approximate: DC/DM flags select between sustain-mode (SL held, RR=5)
   vs. normal ADSR.                                                          */
static uint8_t make_sl_rr(uint8_t sl_opll3, uint8_t rr4, uint8_t eg_type)
{
    /* OPLL SL is 3 bits in the patch [6]/[7] upper nibble bits [3:1].
       Expand to OPL2 4-bit by shifting left 1.                              */
    uint8_t sl = (sl_opll3 & 0x07) << 1;
    uint8_t rr = eg_type ? 5 : (rr4 & 0x0F);   /* EG=1 → fixed release      */
    return (sl << 4) | rr;
}

static void write_channel_operators(uint8_t ch)
{
    /* Resolve instrument patch */
    uint8_t inst = (opll.vol[ch] >> 4) & 0x0F;
    const uint8_t *p = (inst == 0) ? opll.user_patch
                                   : opll_instrument_rom[inst];

    /*
     * p[0] – modulator: AM|VIB|EG|KSR|MULTI
     * p[1] – carrier:   AM|VIB|EG|KSR|MULTI
     * p[2] – modulator: KSL | TL
     * p[3] – carrier:   KSL | DC | DM | FB (OPLL packs FB here)
     * p[4] – modulator: AR | DR
     * p[5] – carrier:   AR | DR
     * p[6] – modulator: SL(3b in [7:5]) | RR
     * p[7] – carrier:   SL(3b in [7:5]) | RR
     */

    uint8_t mod_cell = opl2_mod_cell[ch];
    uint8_t car_cell = opl2_car_cell[ch];

    /* -- 0x20 block: AM, VIB, EG-type, KSR, MULTI ------------------------- */
    opl2_write_cb(0x20 + mod_cell, p[0]);
    opl2_write_cb(0x20 + car_cell, p[1]);

    /* -- 0x40 block: KSL, TL ----------------------------------------------- */
    /* Modulator TL: OPLL vol[ch] low 4 bits are carrier volume (attenuation).
       The modulator TL comes straight from the patch.                        */
    opl2_write_cb(0x40 + mod_cell, p[2]);

    /* Carrier TL: OPLL volume is 4-bit (0=loud, 15=silent), OPL2 TL is 6-bit.
       Scale: opl2_TL = opll_vol * 4  (maps 0-15 → 0-60)                    */
    uint8_t car_vol = (opll.vol[ch] & 0x0F) * 4;
    uint8_t car_ksl = p[3] & 0xC0;
    opl2_write_cb(0x40 + car_cell, car_ksl | car_vol);

    /* -- 0x60 block: AR, DR ------------------------------------------------ */
    opl2_write_cb(0x60 + mod_cell, p[4]);
    opl2_write_cb(0x60 + car_cell, p[5]);

    /* -- 0x80 block: SL, RR ------------------------------------------------ */
    uint8_t dm = (p[3] >> 3) & 1;   /* modulator EG-type / sustain flag      */
    uint8_t dc = (p[3] >> 4) & 1;   /* carrier   EG-type / sustain flag      */
    uint8_t mod_sl3 = (p[6] >> 5) & 0x07;
    uint8_t mod_rr  =  p[6] & 0x0F;
    uint8_t car_sl3 = (p[7] >> 5) & 0x07;
    uint8_t car_rr  =  p[7] & 0x0F;

    opl2_write_cb(0x80 + mod_cell, make_sl_rr(mod_sl3, mod_rr, dm));
    opl2_write_cb(0x80 + car_cell, make_sl_rr(car_sl3, car_rr, dc));

    /* -- 0xC0 block: FB, CON (always FM = 0 for OPLL melodic) -------------- */
    uint8_t fb = (p[3] >> 1) & 0x07;    /* feedback bits [3:1] in OPLL byte  */
    opl2_write_cb(0xC0 + ch, (fb << 1) | 0);   /* CON=0 → FM                */
}

static void write_channel_freq_keyon(uint8_t ch)
{
    uint16_t fnum  = opll.tone[ch] | (((uint16_t)(opll.ctrl[ch] & 0x01)) << 8);
    uint8_t  block = (opll.ctrl[ch] >> 1) & 0x07;
    uint8_t  keyon = (opll.ctrl[ch] >> 4) & 0x01;
    /* sustain bit (bit5 of ctrl) is not directly mirrored on OPL2 per-note;
       OPL2 has no per-note sustain hold – we just ignore it (EG handles it) */

    /* Rhythm channels 7 and 8 require the F-number to be doubled when
     * converting to OPL2.  We prefer to do this by incrementing the block
     * (a left-shift of the whole frequency), clamping to the max of 7.
     * If block is already 7 we instead shift the fnum itself, saturating
     * at the 9-bit maximum of 511.                                          */
    if ((opll.rhythm_ctrl & OPLL_RHYTHM_ENABLE) && (ch == 7 || ch == 8)) {
        if (block < 7)
            block++;
        else
            fnum = (fnum >= 256) ? 511 : (fnum << 1);
    }

    /* OPL2 reg 0xA0+ch = F-number low 8 bits */
    opl2_write_cb(0xA0 + ch, (uint8_t)(fnum & 0xFF));
    /* OPL2 reg 0xB0+ch = KEY-ON | BLOCK | F-num bit 8 */
    opl2_write_cb(0xB0 + ch, (keyon << 5) | (block << 2) | (uint8_t)(fnum >> 8));
}

/* =========================================================================
 * Rhythm mode helpers
 * ========================================================================= */
static void write_rhythm_operators(void)
{
    /* Each patch record covers one channel's modulator and carrier.
       Index 0 = BD (ch6), index 1 = HH+SD (ch7), index 2 = TT+TC (ch8). */
    for (uint8_t i = 0; i < 3; i++) {
        uint8_t ch = 6 + i;
        const uint8_t *p = opll_rhythm_patches[i];
        uint8_t mc = opl2_mod_cell[ch];
        uint8_t cc = opl2_car_cell[ch];

        opl2_write_cb(0x20 + mc, p[0]);
        opl2_write_cb(0x20 + cc, p[1]);
        opl2_write_cb(0x40 + mc, p[2]);
        opl2_write_cb(0x40 + cc, p[3] & 0xC0); /* KSL only; TL not used     */
        opl2_write_cb(0x60 + mc, p[4]);
        opl2_write_cb(0x60 + cc, p[5]);
        opl2_write_cb(0x80 + mc, p[6]);
        opl2_write_cb(0x80 + cc, p[7]);
        opl2_write_cb(0xC0 + ch, 0x00);         /* FM, no feedback            */
    }
}

/* Rhythm trigger register (0x0E) → OPL2 rhythm register (0xBD) */
static void write_rhythm_triggers(void)
{
    /*
     * OPLL 0x0E bits:
     *   bit 5 = rhythm mode enable
     *   bit 4 = BD (bass drum)
     *   bit 3 = SD (snare drum)
     *   bit 2 = TT (tom-tom)
     *   bit 1 = TC (top cymbal)
     *   bit 0 = HH (hi-hat)
     *
     * OPL2 0xBD bits:
     *   bit 7 = AM depth (use 1)
     *   bit 6 = VIB depth (use 0)
     *   bit 5 = rhythm mode enable
     *   bit 4 = BD
     *   bit 3 = SD
     *   bit 2 = TT
     *   bit 1 = TC
     *   bit 0 = HH
     *
     * Bit layout is identical in the lower 6 bits – just OR in AM depth.
     */
    uint8_t val = (opll.rhythm_ctrl & 0x3F) | 0x80; /* AM depth = 1 */
    opl2_write_cb(0xBD, val);
}

/* =========================================================================
 * Public API
 * ========================================================================= */

void opll_to_opl2_init(void (*opl2_write)(const uint8_t reg, const uint8_t val))
{
    opl2_write_cb = opl2_write;

    memset(&opll, 0, sizeof(opll));

    /* Reset OPL2 to a known silent state */
    for (uint8_t r = 0x20; r < 0xF6; r++)
        opl2_write_cb(r, 0x00);

    /* OPL2 waveform select enable (register 0x01 bit 5) */
    opl2_write_cb(0x01, 0x20);
}

/*
 * opll_to_opl2_write()
 *
 * Call this instead of (or in addition to) your real OPLL write.
 * reg  : OPLL register address (0x00-0x38)
 * val  : value to write
 */
void opll_to_opl2_write(uint8_t reg, uint8_t val)
{
    /* -----------------------------------------------------------------------
     * 0x00-0x07 : User patch (modulator bytes 0-3, carrier bytes 4-7)
     * --------------------------------------------------------------------- */
    if (reg <= 0x07) {
        opll.user_patch[reg] = val;
        /* Re-emit operator registers for all channels using instrument 0 */
        for (uint8_t ch = 0; ch < 9; ch++) {
            if (((opll.vol[ch] >> 4) & 0x0F) == 0)
                write_channel_operators(ch);
        }
        return;
    }

    /* -----------------------------------------------------------------------
     * 0x0E : Rhythm control
     * --------------------------------------------------------------------- */
    if (reg == 0x0E) {
        uint8_t was_rhythm = (opll.rhythm_ctrl >> 5) & 1;
        uint8_t now_rhythm = (val >> 5) & 1;
        opll.rhythm_ctrl = val;

        if (now_rhythm && !was_rhythm)
            write_rhythm_operators(); /* load rhythm patches into ch 6-8 */

        write_rhythm_triggers();
        return;
    }

    /* -----------------------------------------------------------------------
     * 0x0F : Test register – ignored
     * --------------------------------------------------------------------- */
    if (reg == 0x0F) {
        opll.test = val;
        return;
    }

    /* -----------------------------------------------------------------------
     * 0x10-0x18 : F-number LSB (channels 0-8)
     * --------------------------------------------------------------------- */
    if (reg >= 0x10 && reg <= 0x18) {
        uint8_t ch = reg - 0x10;
        opll.tone[ch] = val;
        write_channel_freq_keyon(ch);
        return;
    }

    /* -----------------------------------------------------------------------
     * 0x20-0x28 : Sustain | Key-on | Block | F-number MSB (channels 0-8)
     * --------------------------------------------------------------------- */
    if (reg >= 0x20 && reg <= 0x28) {
        uint8_t ch = reg - 0x20;
        opll.ctrl[ch] = val;
        write_channel_freq_keyon(ch);
        return;
    }

    /* -----------------------------------------------------------------------
     * 0x30-0x38 : Instrument (upper nibble) | Volume (lower nibble)
     * --------------------------------------------------------------------- */
    if (reg >= 0x30 && reg <= 0x38) {
        uint8_t ch = reg - 0x30;
        opll.vol[ch] = val;
        write_channel_operators(ch);   /* patch may have changed */
        write_channel_freq_keyon(ch);  /* re-emit in case something changed  */
        return;
    }

    /* Unknown register – silently ignore */
}