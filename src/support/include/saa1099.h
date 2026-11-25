/*
 * saa1099.h - SAA1099 register definitions
 *
 * This file defines the register numbers and bit masks for the Philips
 * SAA1099 sound chip.
 *
 * The SAA1099 is write-only: registers cannot be read back, so keep a
 * software shadow if you need to know what was written.
 */

#ifndef __SAA1099_H
#define __SAA1099_H

#include <stdint.h>

/* ------------------------------------------------------------------ */
/* SAA1099 PSG registers (0x00 - 0x1F)                                */
/* ------------------------------------------------------------------ */
#define SAA1099_NUMBER_OF_CHANNELS 6

#define SAA1099_AMP_CHANNEL(ch)    (0x00 + (ch))   /* 0..5 */
#define SAA1099_FREQ_CHANNEL(ch)   (0x08 + (ch))   /* 0..5 */

/* Octave registers: 3 bits per channel, two channels per register.   */
/*   0x10: channel 0 = bits 0-2, channel 1 = bits 4-6                 */
/*   0x11: channel 2 = bits 0-2, channel 3 = bits 4-6                 */
/*   0x12: channel 4 = bits 0-2, channel 5 = bits 4-6                 */
#define SAA1099_OCT_1_0            0x10
#define SAA1099_OCT_3_2            0x11
#define SAA1099_OCT_5_4            0x12
#define SAA1099_OCTAVE_CHANNEL_MASK  0x01  /* channel & mask: 0 = even (low nibble), 1 = odd (high nibble) */
#define SAA1099_OCTAVE_CHANNEL_SHIFT 1     /* channel >> shift = octave register offset (0..2) */
#define SAA1099_OCTAVE_PAIR_SHIFT    4     /* bit shift of the odd channel's octave field */
#define SAA1099_OCTAVE_REGISTER(ch) (0x10 + ((ch) >> SAA1099_OCTAVE_CHANNEL_SHIFT))
#define SAA1099_OCTAVE_SHIFT(ch)    ((((ch) & SAA1099_OCTAVE_CHANNEL_MASK) != 0) ? SAA1099_OCTAVE_PAIR_SHIFT : 0)

#define SAA1099_FREQ_ENABLE        0x14  /* tone enable, 1 bit per channel 0..5  */
#define SAA1099_NOISE_ENABLE       0x15  /* noise enable, 1 bit per channel 0..5 */

/* Noise generator clock selection: one register for both generators. */
#define SAA1099_NOISE_GENERATOR    0x16  /* bits 0-1 = generator 0, bits 4-5 = generator 1 */
#define SAA1099_NOISE_GENERATOR_0  SAA1099_NOISE_GENERATOR  /* compatibility alias */

#define SAA1099_ENVELOPE_GENERATOR_0 0x18
#define SAA1099_ENVELOPE_GENERATOR_1 0x19

/* NOTE: 0x17, 0x1A and 0x1B are not SAA1099 registers. The two below  */
/* are kept only for hardware that might map something there; the real */
/* chip ignores writes to them.                                        */
#define SAA1099_MIXER_CONTROL      0x1A  /* hardware-specific, not an SAA1099 register */
#define SAA1099_ATTENUATION_ENABLE 0x1B  /* hardware-specific, not an SAA1099 register */

#define SAA1099_RESET_SOUND_ENABLE 0x1C  /* master enable/reset */
#define SAA1099_SOUND_ENABLE       0x01  /* bit 0: enable all sound output */
#define SAA1099_SOUND_RESET        0x02  /* bit 1: synchronise/reset oscillators and noise generators */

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
/* Noise generator controls (register 0x16)                           */
/* ------------------------------------------------------------------ */
#define SAA1099_NOISE_0_31KHZ                  0b00000000
#define SAA1099_NOISE_0_15KHZ                  0b00000001
#define SAA1099_NOISE_0_7KHZ                   0b00000010
#define SAA1099_NOISE_0_VARIABLE               0b00000011

#define SAA1099_NOISE_1_31KHZ                  0b00000000
#define SAA1099_NOISE_1_15KHZ                  0b00010000
#define SAA1099_NOISE_1_7KHZ                   0b00100000
#define SAA1099_NOISE_1_VARIABLE               0b00110000

/* ------------------------------------------------------------------ */
/* Amplitude controls                                                 */
/*   bits 0-3 = LEFT level, bits 4-7 = RIGHT level                    */
/* ------------------------------------------------------------------ */
#define SAA1099_AMP_LEVEL_MASK     0x0F
#define SAA1099_AMP_RIGHT_SHIFT    4

#define SAA1099_AMP_LEFT(val)      ((uint8_t)((val) & SAA1099_AMP_LEVEL_MASK))
#define SAA1099_AMP_RIGHT(val)     ((uint8_t)(((val) & SAA1099_AMP_LEVEL_MASK) << SAA1099_AMP_RIGHT_SHIFT))
#define SAA1099_AMP(left, right)   ((uint8_t)(SAA1099_AMP_LEFT(left) | SAA1099_AMP_RIGHT(right)))

/* ------------------------------------------------------------------ */
/* Octave helpers (3 bits per channel)                                */
/* ------------------------------------------------------------------ */
#define SAA1099_OCTAVE_MASK        0x07

static inline uint8_t saa1099_octave_value(uint8_t octave) {
    return (uint8_t)(octave & SAA1099_OCTAVE_MASK);
}

/* Value for an octave register: even channel in the low nibble, odd channel in the high nibble. */
static inline uint8_t saa1099_octave_pair_value(uint8_t octave_even, uint8_t octave_odd) {
    return (uint8_t)((octave_even & SAA1099_OCTAVE_MASK) |
                     ((octave_odd & SAA1099_OCTAVE_MASK) << 4));
}

/* ------------------------------------------------------------------ */
/* Tone enable bits (register 0x14)                                   */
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
static inline uint8_t saa1099_freq_enable_value(uint8_t ch0, uint8_t ch1, uint8_t ch2,
                                                uint8_t ch3, uint8_t ch4, uint8_t ch5) {
    return (uint8_t)(((ch0 & 1) << 0) | ((ch1 & 1) << 1) | ((ch2 & 1) << 2) |
                     ((ch3 & 1) << 3) | ((ch4 & 1) << 4) | ((ch5 & 1) << 5));
}

/* Noise enable (register 0x15): one bit per tone channel 0..5. */
static inline uint8_t saa1099_noise_enable_value(uint8_t ch0, uint8_t ch1, uint8_t ch2,
                                                 uint8_t ch3, uint8_t ch4, uint8_t ch5) {
    return (uint8_t)(((ch0 & 1) << 0) | ((ch1 & 1) << 1) | ((ch2 & 1) << 2) |
                     ((ch3 & 1) << 3) | ((ch4 & 1) << 4) | ((ch5 & 1) << 5));
}

#endif /* __SAA1099_H */