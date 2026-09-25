/*
 * sid.h - SID register definitions
 *
 * This file defines the register numbers and bit masks for the MOS Technology
 * SID (6581/8580) synthesizer chip.
 */

 #pragma once

#include <stdint.h>

/* ------------------------------------------------------------------ */
/* SID (6581/8580) registers                                          */
/* ------------------------------------------------------------------ */
#define SID_REG_VOICE1_FREQ_LO         0x00
#define SID_REG_VOICE1_FREQ_HI         0x01
#define SID_REG_VOICE1_PW_LO           0x02
#define SID_REG_VOICE1_PW_HI           0x03
#define SID_REG_VOICE1_CONTROL         0x04
#define SID_REG_VOICE1_ATTACK_DECAY    0x05
#define SID_REG_VOICE1_SUSTAIN_RELEASE 0x06

#define SID_REG_VOICE2_FREQ_LO         0x07
#define SID_REG_VOICE2_FREQ_HI         0x08
#define SID_REG_VOICE2_PW_LO           0x09
#define SID_REG_VOICE2_PW_HI           0x0A
#define SID_REG_VOICE2_CONTROL         0x0B
#define SID_REG_VOICE2_ATTACK_DECAY    0x0C
#define SID_REG_VOICE2_SUSTAIN_RELEASE 0x0D

#define SID_REG_VOICE3_FREQ_LO         0x0E
#define SID_REG_VOICE3_FREQ_HI         0x0F
#define SID_REG_VOICE3_PW_LO           0x10
#define SID_REG_VOICE3_PW_HI           0x11
#define SID_REG_VOICE3_CONTROL         0x12
#define SID_REG_VOICE3_ATTACK_DECAY    0x13
#define SID_REG_VOICE3_SUSTAIN_RELEASE 0x14

#define SID_REG_FILTER_CUTOFF_LO       0x15
#define SID_REG_FILTER_CUTOFF_HI       0x16
#define SID_REG_FILTER_RES_FILT        0x17
#define SID_REG_FILTER_MODE_VOL        0x18

#define SID_REG_POT_X                  0x19  // read-only analog input
#define SID_REG_POT_Y                  0x1A  // read-only analog input
#define SID_REG_OSC3_OUTPUT            0x1B  // read-only
#define SID_REG_ENV_OUTPUT             0x1C  // read-only
#define SID_REG_RESERVED_1             0x1D
#define SID_REG_RESERVED_2             0x1E
#define SID_REG_RESERVED_3             0x1F

/* ------------------------------------------------------------------ */
/* Voice control bits (SID_REG_VOICEn_CONTROL)                        */
/* ------------------------------------------------------------------ */
#define SID_CTRL_GATE                (1u << 0)
#define SID_CTRL_SYNC                (1u << 1)
#define SID_CTRL_RING_MOD            (1u << 2)
#define SID_CTRL_TEST                (1u << 3)
#define SID_CTRL_TRIANGLE            (1u << 4)
#define SID_CTRL_SAWTOOTH            (1u << 5)
#define SID_CTRL_PULSE               (1u << 6)
#define SID_CTRL_NOISE               (1u << 7)

/* ------------------------------------------------------------------ */
/* Filter mode / voice enable / global volume                         */
/* (SID_REG_FILTER_MODE_VOL)                                          */
/* ------------------------------------------------------------------ */
#define SID_FILTER_MODE_LOW_PASS     (1u << 0)
#define SID_FILTER_MODE_BAND_PASS    (1u << 1)
#define SID_FILTER_MODE_HIGH_PASS    (1u << 2)
#define SID_FILTER_MODE_MODULATION   (1u << 3)  // ENV/OSC modulation on 8580, typically unused on 6581

#define SID_FILTER_VOICE1_ENABLE     (1u << 0)
#define SID_FILTER_VOICE2_ENABLE     (1u << 1)
#define SID_FILTER_VOICE3_ENABLE     (1u << 2)
#define SID_FILTER_NOISE_ENABLE      (1u << 3)

#define SID_VOLUME_MASK              0x0F
#define SID_VOLUME_LEVEL(n)          ((uint8_t)((n) & SID_VOLUME_MASK))

/* ------------------------------------------------------------------ */
/* Voice register index helpers (SID_REG_VOICEn_*)                    */
/* ------------------------------------------------------------------ */
static inline uint8_t sid_voice_freq_lo_reg(unsigned voice) {
    return (uint8_t)(0x00 + (voice) * 7);
}

static inline uint8_t sid_voice_freq_hi_reg(unsigned voice) {
    return (uint8_t)(0x01 + (voice) * 7);
}

static inline uint8_t sid_voice_pw_lo_reg(unsigned voice) {
    return (uint8_t)(0x02 + (voice) * 7);
}

static inline uint8_t sid_voice_pw_hi_reg(unsigned voice) {
    return (uint8_t)(0x03 + (voice) * 7);
}

static inline uint8_t sid_voice_control_reg(unsigned voice) {
    return (uint8_t)(0x04 + (voice) * 7);
}

static inline uint8_t sid_voice_attack_decay_reg(unsigned voice) {
    return (uint8_t)(0x05 + (voice) * 7);
}

static inline uint8_t sid_voice_sustain_release_reg(unsigned voice) {
    return (uint8_t)(0x06 + (voice) * 7);
}

