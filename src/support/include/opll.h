/* opll.h - OPLL (YM2413) interface */
/*
 * This file defines the register numbers, bit masks, and constants for
 * the Yamaha OPLL (YM2413) FM synthesis chip. 
 */

#ifndef __OPLL_H
#define __OPLL_H

/* ------------------------------------------------------------------ */
/* Number of channels for Yamaha OPLL (YM2413)                        */
/* ------------------------------------------------------------------ */
#define OPLL_FM_CHANNELS               9

/* ------------------------------------------------------------------ */
/* Instrument/Patch selection registers (0x00-0x08)                   */
/* One register per channel for selecting predefined or custom        */
/* instruments                                                        */
/* ------------------------------------------------------------------ */
#define OPLL_REG_INSTRUMENT_BASE       0x00
#define   OPLL_INSTRUMENT_MASK         0x0F  /* Instrument number (0-15) */

/* ------------------------------------------------------------------ */
/* Rhythm mode control register (0x0E)                                */
/* ------------------------------------------------------------------ */
#define OPLL_REG_RHYTHM_MODE           0x0E
#define   OPLL_RHYTHM_ENABLE           0x20

/* ------------------------------------------------------------------ */
/* Percussion key-on/off bits share the rhythm mode register (0x0E).  */
/* In rhythm mode, channels 6, 7, 8 become percussion sources.        */
/* ------------------------------------------------------------------ */
#define OPLL_REG_PERCUSSION_CONTROL    OPLL_REG_RHYTHM_MODE
#define   OPLL_BASSDRUM_ON             0x10  /* Rhythm channel 6 */
#define   OPLL_SNAREDRUM_ON            0x08  /* Rhythm channel 7 */
#define   OPLL_TOMTOM_ON               0x04  /* Rhythm channel 8 */
#define   OPLL_CYMBAL_ON               0x02  /* Rhythm channel 8 */
#define   OPLL_HIHAT_ON                0x01  /* Rhythm channel 7 */

/* ------------------------------------------------------------------ */
/* F-number low byte registers (0x10-0x18)                            */
/* One register per channel                                           */
/* ------------------------------------------------------------------ */
#define OPLL_REG_FNUM_LOW_BASE         0x10
#define   OPLL_FNUM_LOW_MASK           0xFF

/* ------------------------------------------------------------------ */
/* Key-On / Block / F-number high bits (0x20-0x28)                    */
/* One register per channel                                           */
/* ------------------------------------------------------------------ */
#define OPLL_REG_KEYON_BLOCK_BASE      0x20
#define   OPLL_KEYON_BIT               0x10
#define   OPLL_KEYOFF_MASK             0xEF
#define   OPLL_SUSTAIN_BIT             0x20
#define   OPLL_BLOCKNUM_MASK           0x0E  /* Octave (block) */
#define   OPLL_FNUM_HIGH_MASK          0x01  /* High bit of F-number */

/* ------------------------------------------------------------------ */
/* Volume/Instrument level registers (0x30-0x38)                      */
/* One register per channel                                           */
/* ------------------------------------------------------------------ */
#define OPLL_REG_VOLUME_BASE           0x30
#define   OPLL_VOLUME_MASK             0x0F  /* Channel output level */

/* ------------------------------------------------------------------ */
/* Custom instrument definition registers (0x00-0x08)                 */
/* Only used when instrument 0 (custom) is selected                   */
/* Registers 0x00-0x08 define the custom instrument parameters        */
/* ------------------------------------------------------------------ */
#define OPLL_REG_CUSTOM_MOD_AMVIB      0x00  /* Modulator AM/VIB/EG/KSR/Multiple */
#define   OPLL_TREMOLO_ON              0x80
#define   OPLL_VIBRATO_ON              0x40
#define   OPLL_SUSTAIN_ON              0x20
#define   OPLL_KSR                     0x10  /* Key scaling rate */
#define   OPLL_MULTIPLE_MASK           0x0F  /* Frequency multiplier */

#define OPLL_REG_CUSTOM_CAR_AMVIB      0x01  /* Carrier AM/VIB/EG/KSR/Multiple */

#define OPLL_REG_CUSTOM_MOD_KSLTL      0x02  /* Modulator KSL/Total Level */
#define   OPLL_KSL_MASK                0xC0  /* Key scale level */
#define   OPLL_TOTAL_LEVEL_MASK        0x3F  /* Total level (volume) */

#define OPLL_REG_CUSTOM_CAR_KSLTL      0x03  /* Carrier KSL/Total Level */

#define OPLL_REG_CUSTOM_MOD_ARDR       0x04  /* Modulator Attack Rate / Decay Rate */
#define   OPLL_ATTACK_RATE_MASK        0xF0
#define   OPLL_DECAY_RATE_MASK         0x0F

#define OPLL_REG_CUSTOM_CAR_ARDR       0x05  /* Carrier Attack Rate / Decay Rate */

#define OPLL_REG_CUSTOM_MOD_SLRR       0x06  /* Modulator Sustain Level / Release Rate */
#define   OPLL_SUSTAIN_LEVEL_MASK      0xF0
#define   OPLL_RELEASE_RATE_MASK       0x0F

#define OPLL_REG_CUSTOM_CAR_SLRR       0x07  /* Carrier Sustain Level / Release Rate */

#define OPLL_REG_CUSTOM_FEEDBACK       0x08  /* Feedback / Connection */
#define   OPLL_FEEDBACK_MASK           0x0E  /* Feedback amount */
#define   OPLL_CONNECTION_BIT          0x01  /* 0=FM, 1=AM */

/* ------------------------------------------------------------------ */
/* Instrument numbers for predefined patches (0-15)                   */
/* Instrument 0 is reserved for custom definitions                    */
/* ------------------------------------------------------------------ */
#define OPLL_INSTRUMENT_CUSTOM         0x00
#define OPLL_INSTRUMENT_VIOLIN         0x01
#define OPLL_INSTRUMENT_GUITAR         0x02
#define OPLL_INSTRUMENT_PIANO          0x03
#define OPLL_INSTRUMENT_FLUTE          0x04
#define OPLL_INSTRUMENT_CLARINET       0x05
#define OPLL_INSTRUMENT_OBOE           0x06
#define OPLL_INSTRUMENT_TRUMPET        0x07
#define OPLL_INSTRUMENT_ORGAN          0x08
#define OPLL_INSTRUMENT_HORN           0x09
#define OPLL_INSTRUMENT_SYNTHESIZER    0x0A
#define OPLL_INSTRUMENT_HARPSICHORD    0x0B
#define OPLL_INSTRUMENT_VIBRAPHONE     0x0C
#define OPLL_INSTRUMENT_SYNTH_BASS     0x0D
#define OPLL_INSTRUMENT_ACOUSTIC_BASS  0x0E
#define OPLL_INSTRUMENT_ELECTRIC_GUITAR 0x0F

/* ------------------------------------------------------------------ */
/* Rhythm percussion sources (in rhythm mode)                         */
/* Channels 6, 7, 8 are used for rhythm                               */
/* ------------------------------------------------------------------ */
#define OPLL_RHYTHM_BASSDRUM           6     /* Bass drum */
#define OPLL_RHYTHM_SNARE_TOMTOM       7     /* Snare and tom-tom */
#define OPLL_RHYTHM_CYMBAL_HIHAT       8     /* Cymbal and hi-hat */

/* ------------------------------------------------------------------ */
/* Helper macros for calculating register offsets                     */
/* ------------------------------------------------------------------ */
#define OPLL_REG_INSTRUMENT(ch)        (OPLL_REG_INSTRUMENT_BASE + (ch))
#define OPLL_REG_FNUM_LOW(ch)          (OPLL_REG_FNUM_LOW_BASE + (ch))
#define OPLL_REG_KEYON_BLOCK(ch)       (OPLL_REG_KEYON_BLOCK_BASE + (ch))
#define OPLL_REG_INST_VOLUME(ch)       (OPLL_REG_VOLUME_BASE + (ch))

#endif /* __OPLL_H */