/*
 * opll_to_opl2.h
 *
 * YM2413 (OPLL) -> YM3812 (OPL2) register write translator.
 *
 * Include this header in any translation unit that needs to drive the
 * converter.  Link against opll_to_opl2.c and provide one symbol of your
 * own (see "Required callback" below).
 *
 * Quick-start
 * -----------
 *   #include "opll_to_opl2.h"
 *
 *   // Implement the write-back to your real OPL2 hardware or emulator:
 *   void opl2_write_cb(uint8_t reg, uint8_t val) {
 *       my_opl2_port_write(reg, val);
 *   }
 *
 *   int main(void) {
 *       opll_to_opl2_init();
 *       opll_to_opl2_write(0x10, 0x61);   // F-number low, channel 0
 *       opll_to_opl2_write(0x20, 0x14);   // Key-on + block, channel 0
 *       // ...
 *   }
 */

#ifndef OPLL_TO_OPL2_H
#define OPLL_TO_OPL2_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/* =========================================================================
 * OPLL register map constants (for reference / documentation)
 *
 * Pass these as the `reg` argument to opll_to_opl2_write().
 * ========================================================================= */

/* User-defined instrument patch (8 bytes, one per register) */
#define OPLL_REG_USER_PATCH_BASE    0x00u   /* 0x00 – 0x07 */

/* Rhythm / test control */
#define OPLL_REG_RHYTHM             0x0Eu   /* rhythm mode + drum key-ons    */
#define OPLL_REG_TEST               0x0Fu   /* test register (ignored)       */

/* Per-channel registers (ch = 0-8; add ch to the base address) */
#define OPLL_REG_FNUM_LO_BASE       0x10u   /* 0x10 – 0x18: F-number [7:0]  */
#define OPLL_REG_CTRL_BASE          0x20u   /* 0x20 – 0x28: SUS|KEY|BLK|FHI */
#define OPLL_REG_INST_VOL_BASE      0x30u   /* 0x30 – 0x38: INST[7:4]|VOL   */

/* Bit masks for OPLL_REG_CTRL_BASE + ch */
#define OPLL_CTRL_FNUM_HI           (1u << 0)   /* F-number bit 8            */
#define OPLL_CTRL_BLOCK_SHIFT       1           /* BLOCK field starts at bit1*/
#define OPLL_CTRL_BLOCK_MASK        (0x07u << OPLL_CTRL_BLOCK_SHIFT)
#define OPLL_CTRL_KEY_ON            (1u << 4)   /* key-on strobe             */
#define OPLL_CTRL_SUSTAIN           (1u << 5)   /* sustain (hold note)       */

/* Bit masks for OPLL_REG_RHYTHM (0x0E) */
#define OPLL_RHYTHM_HH              (1u << 0)   /* hi-hat trigger            */
#define OPLL_RHYTHM_TC              (1u << 1)   /* top cymbal trigger        */
#define OPLL_RHYTHM_TT              (1u << 2)   /* tom-tom trigger           */
#define OPLL_RHYTHM_SD              (1u << 3)   /* snare drum trigger        */
#define OPLL_RHYTHM_BD              (1u << 4)   /* bass drum trigger         */
#define OPLL_RHYTHM_ENABLE          (1u << 5)   /* rhythm mode enable        */

/* Number of melodic channels available */
#define OPLL_MELODIC_CHANNELS       9u
/* Number of melodic channels available in rhythm mode (ch6-8 become drums) */
#define OPLL_MELODIC_CHANNELS_RHY   6u
/* Number of OPL2 channels repurposed for rhythm (ch6, ch7, ch8).
 * Also equals the number of rhythm patch records in the OPLL ROM. */
#define OPLL_RHYTHM_CHANNELS        3u
/* Number of individual drum voices across those 3 channels:
 *   ch6 → Bass Drum (both operators = 1 voice)
 *   ch7 → Hi-Hat (modulator) + Snare Drum (carrier) = 2 voices
 *   ch8 → Tom-Tom (modulator) + Top Cymbal (carrier) = 2 voices */
#define OPLL_RHYTHM_VOICES          5u
/* Number of built-in instrument presets (0 = user patch, 1-15 = ROM) */
#define OPLL_NUM_INSTRUMENTS        16u

/* =========================================================================
 * OPL2 register map constants (for reference / documentation)
 *
 * These are the registers that opl2_write_cb() will be called with.
 * ========================================================================= */

#define OPL2_REG_TEST               0x01u   /* waveform select enable (bit5) */
#define OPL2_REG_AM_VIB_RHYTHM      0xBDu   /* AM depth, VIB depth, rhythm   */

/* Operator register blocks (add cell offset 0-20 for specific operator) */
#define OPL2_REG_AM_VIB_EG_KSR_MULT 0x20u
#define OPL2_REG_KSL_TL             0x40u
#define OPL2_REG_AR_DR              0x60u
#define OPL2_REG_SL_RR              0x80u
#define OPL2_REG_WAVE_SELECT        0xE0u

/* Channel register blocks (add channel 0-8) */
#define OPL2_REG_FNUM_LO            0xA0u
#define OPL2_REG_KEYON_BLOCK_FNUM_HI 0xB0u
#define OPL2_REG_FB_CON             0xC0u

// /* =========================================================================
//  * Required callback (you implement this)
//  *
//  * The translator calls this function for every OPL2 register write it needs
//  * to emit.  Implement it to forward the write to your OPL2 hardware port,
//  * emulation core, or VGM logger.
//  *
//  *   reg : OPL2 register address (0x01 – 0xF5)
//  *   val : byte to write
//  *
//  * The callback may be called multiple times per opll_to_opl2_write() call
//  * (up to ~16 times when an instrument or patch changes).
//  * ========================================================================= */
// extern void opl2_write_cb(uint8_t reg, uint8_t val);

/* =========================================================================
 * Public API
 * ========================================================================= */

/**
 * opll_to_opl2_init()
 *
 * Reset the internal OPLL soft-copy state and bring the OPL2 to a known
 * silent state.  Must be called once before any opll_to_opl2_write() calls,
 * and may be called again to perform a full reset (e.g. when starting a new
 * song).
 *
 * @param opl2_write Callback function to write to the OPL2 registers
 * 
 * Side effects:
 *   - Sets the callbak used to write to the OPL2 registers
 *   - Zeroes all internal OPLL register shadow copies.
 *   - Calls opl2_write_cb() for every OPL2 operator/channel register to
 *     silence and reset the chip (registers 0x20–0xF5 set to 0x00).
 *   - Enables OPL2 waveform selection (register 0x01 = 0x20).
 */
void opll_to_opl2_init(void (*opl2_write)(const uint8_t reg, const uint8_t val));

/**
 * opll_to_opl2_write()
 *
 * Translate one OPLL register write into the equivalent OPL2 register
 * write(s), emitted via opl2_write_cb().
 *
 * @param reg   OPLL destination register (0x00 – 0x38).
 *              Writes to unknown addresses are silently ignored.
 * @param val   8-bit value to write to that register.
 *
 * Register ranges handled:
 *   0x00–0x07  User instrument patch bytes 0-7.
 *              All channels currently using instrument 0 are updated.
 *   0x0E       Rhythm control (drum key-ons + rhythm mode enable).
 *              Entering rhythm mode for the first time loads drum patches
 *              into OPL2 channels 6-8.
 *   0x0F       Test register — stored but otherwise ignored.
 *   0x10–0x18  F-number low byte for channels 0-8.
 *   0x20–0x28  Sustain / key-on / block / F-number MSB for channels 0-8.
 *   0x30–0x38  Instrument select (upper nibble) + volume (lower nibble)
 *              for channels 0-8.  A patch change re-programs all operator
 *              registers for that channel.
 */
void opll_to_opl2_write(uint8_t reg, uint8_t val);

#ifdef __cplusplus
}
#endif

#endif /* OPLL_TO_OPL2_H */