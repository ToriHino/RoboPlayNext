/*
 * saa1099.h - SAA1099 register definitions
 *
 * This file defines the register numbers and bit masks for the Philips
 * SAA1099 sound chip.
 */

#ifndef __SAA1099_H
#define __SAA1099_H

#include <stdint.h>

/* ------------------------------------------------------------------ */
/* SAA1099 PSG registers (0x00 - 0x1F)                                */
/* ------------------------------------------------------------------ */
#define SAA1099_NUMBER_OF_CHANNELS 9

#define SAA1099_AMP_CHANNEL(ch)    (0x00 + (ch))   // 0..8
#define SAA1099_FREQ_CHANNEL(ch)   (0x08 + (ch))   // 0..8

#define SAA1099_OCT_1_0            0x10
#define SAA1099_OCT_3_2            0x11
#define SAA1099_OCT_5_4            0x12
#define SAA1099_OCTAVE_CHANNEL_MASK 0x01
#define SAA1099_OCTAVE_CHANNEL_SHIFT 1
#define SAA1099_OCTAVE_PAIR_SHIFT 4

#define SAA1099_FREQ_ENABLE        0x14  // channel enable bits, 6 bits for tone channels 0..5
#define SAA1099_NOISE_ENABLE       0x15  // noise enable bits, 2 bits for noise generators

#define SAA1099_NOISE_GENERATOR_0  0x16
#define SAA1099_NOISE_GENERATOR_1  0x17

#define SAA1099_ENVELOPE_GENERATOR_0 0x18
#define SAA1099_ENVELOPE_GENERATOR_1 0x19

#define SAA1099_MIXER_CONTROL      0x1A  // hardware-specific: tone/noise mixing and drive
#define SAA1099_ATTENUATION_ENABLE 0x1B  // attenuation enable bits (0..5 tone channels)

#define SAA1099_RESET_SOUND_ENABLE 0x1C  // master enable/reset

/* ------------------------------------------------------------------ */
/* Envelope generator controls                                        */
/* ------------------------------------------------------------------ */
#define SAA1099_ENVELOPE_LEFT_RIGHT_SAME       0b00000000
#define SAA1099_ENVELOPE_LEFT_RIGHT_INVERSE    0b00000001

#define SAA1099_ENVELOPE_MODE_ZERO             0b00000000
#define SAA1099_ENVELOPE_MODE_MAXIMUM          0b00000010
#define SAA1099_ENVELOPE_MODE_DECAY            0b00000100
#define SAA1099_ENVELOPE_MODE_REPEAT_DECAY     0b00000110
#define SAA1099_ENVELOPE_MODE_TRIANGLE         0b00001000
#define SAA1099_ENVELOPE_MODE_REPEAT_TRIANGLE  0b00001010
#define SAA1099_ENVELOPE_MODE_ATTACK           0b00001100
#define SAA1099_ENVELOPE_MODE_REPEAT_ATTACK    0b00001110

#define SAA1099_ENVELOPE_BITS_4                0b00000000
#define SAA1099_ENVELOPE_BITS_3                0b00010000

#define SAA1099_ENVELOPE_INTERNAL_CLOCK        0b00000000
#define SAA1099_ENVELOPE_EXTERNAL_CLOCK        0b00100000

#define SAA1099_ENVELOPE_RESET                 0b00000000
#define SAA1099_ENVELOPE_ENABLED               0b10000000

/* ------------------------------------------------------------------ */
/* Noise generator controls                                           */
/* ------------------------------------------------------------------ */
#define SAA1099_NOISE_0_VARIABLE               0b00000011
#define SAA1099_NOISE_1_VARIABLE               0b00110000

/* ------------------------------------------------------------------ */
/* Amplitude controls                                                 */
/* ------------------------------------------------------------------ */
#define SAA1099_AMP_LEVEL_MASK     0x0F
#define SAA1099_AMP_LEFT_RIGHT     0x10

#define SAA1099_AMP_LEFT(val)      ((uint8_t)(((val) & SAA1099_AMP_LEVEL_MASK) | SAA1099_AMP_LEFT_RIGHT))
#define SAA1099_AMP_RIGHT(val)     ((uint8_t)((val) & SAA1099_AMP_LEVEL_MASK))

/* ------------------------------------------------------------------ */
/* Octave helpers (3 bits per pair in octave registers)               */
/* ------------------------------------------------------------------ */
#define SAA1099_OCTAVE_MASK        0x07

static inline uint8_t saa1099_octave_value(int octave) {
    return (uint8_t)((octave) & SAA1099_OCTAVE_MASK);
}

/* ------------------------------------------------------------------ */
/* Mixer bits                                                         */
/* ------------------------------------------------------------------ */
#define SAA1099_MIXER_TONE_CH0     (1 << 0)
#define SAA1099_MIXER_TONE_CH1     (1 << 1)
#define SAA1099_MIXER_TONE_CH2     (1 << 2)
#define SAA1099_MIXER_TONE_CH3     (1 << 3)
#define SAA1099_MIXER_TONE_CH4     (1 << 4)
#define SAA1099_MIXER_TONE_CH5     (1 << 5)

#define SAA1099_NOISE_GEN0         0x00
#define SAA1099_NOISE_GEN1         0x01

/* ------------------------------------------------------------------ */
/* Convenience helpers                                                */
/* ------------------------------------------------------------------ */
static inline uint8_t saa1099_freq_enable_value(int ch0, int ch1, int ch2, int ch3, int ch4, int ch5) {
    return (uint8_t)(((ch0 & 1) << 0) | ((ch1 & 1) << 1) | ((ch2 & 1) << 2) |
                     ((ch3 & 1) << 3) | ((ch4 & 1) << 4) | ((ch5 & 1) << 5));
}

static inline uint8_t saa1099_noise_enable_value(int n0, int n1) {
    return (uint8_t)(((n0 & 1) << 0) | ((n1 & 1) << 1));
}

#endif /* __SAA1099_H */