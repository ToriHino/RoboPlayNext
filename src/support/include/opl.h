/*
 * opl.h - OPL register definitions
 *
 * This file defines the register numbers and bit masks for the OPL FM 
 * synthesis chips (MSX-AUDIO / OPL1, OPL2, OPL3 and OPL4). 
 */

#ifndef __OPL_H
#define __OPL_H

#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Number of channels per OPL type                                    */               
/* ------------------------------------------------------------------ */
#define OPL_1_FM_CHANNELS           9
#define OPL_2_FM_CHANNELS           9
#define OPL_3_FM_CHANNELS           18
#define OPL_3_FM_CHANNELS_PER_ARRAY 9
#define OPL_4_FM_CHANNELS           18
#define OPL_4_FM_CHANNELS_PER_ARRAY 9
#define OPL_4_WAVE_CHANNELS         24

/* ------------------------------------------------------------------ */
/* Register numbers for the global registers                          */
/* ------------------------------------------------------------------ */
#define OPL_REG_TEST			0x01
#define   OPL_ENABLE_WAVE_SELECT	0x20

#define OPL_REG_TIMER1			0x02
#define OPL_REG_TIMER2			0x03
#define OPL_REG_TIMER_CONTROL		0x04	  /* Array 0 */
#define   OPL_IRQ_RESET		  0x80
#define   OPL_TIMER1_MASK		0x40
#define   OPL_TIMER2_MASK		0x20
#define   OPL_MASK_EDS_BIT  0x10        /* MSX-AUDIO only */
#define   OPL_TIMER1_START	0x01
#define   OPL_TIMER2_START	0x02
#define   OPL_MASKBUF_RDY   0x08        /* MSX-AUDIO only */

#define OPL_REG_CONNECTION_SELECT	0x04	/* Array 1 */
#define   OPL_LEFT_4OP_0		0x01
#define   OPL_LEFT_4OP_1		0x02
#define   OPL_LEFT_4OP_2		0x04
#define   OPL_RIGHT_4OP_0		0x08
#define   OPL_RIGHT_4OP_1		0x10
#define   OPL_RIGHT_4OP_2		0x20

#define OPL_REG_MODE			0x05	  /* Array 1 */
#define   OPL_OPL2_ENABLE   0x00      /* OPL2 mode */
#define   OPL_OPL3_ENABLE		0x01    	/* OPL3 mode */
#define   OPL_OPL4_ENABLE		0x03	    /* OPL4 mode */

#define OPL_REG_KBD_SPLIT		0x08	/* Array 0 */
#define   OPL_COMPOSITE_SINE_WAVE_MODE	0x80	/* Don't use with OPL-3? */
#define   OPL_KEYBOARD_SPLIT		        0x40

#define OPL_REG_PERCUSSION		0xBD	/* Array 0 */
#define   OPL_TREMOLO_DEPTH		  0x80
#define   OPL_VIBRATO_DEPTH		  0x40
#define	  OPL_PERCUSSION_ENABLE	0x20
#define   OPL_BASSDRUM_ON		    0x10
#define   OPL_SNAREDRUM_ON		  0x08
#define   OPL_TOMTOM_ON		      0x04
#define   OPL_CYMBAL_ON		      0x02
#define   OPL_HIHAT_ON			    0x01

/* ------------------------------------------------------------------ */
/* Offsets to the register banks for operators. To get the register   */ 
/* number just add the operator offset to the bank offset             */
/*                                                                    */
/* AM/VIB/EG/KSR/Multiple (0x20 to 0x35)                              */
/* ------------------------------------------------------------------ */
#define OPL_REG_AM_VIB			0x20
#define   OPL_TREMOLO_ON		0x80
#define   OPL_VIBRATO_ON		0x40
#define   OPL_SUSTAIN_ON		0x20
#define   OPL_KSR			      0x10	/* Key scaling rate */
#define   OPL_MULTIPLE_MASK	0x0F	/* Frequency multiplier */

/* ------------------------------------------------------------------ */
/* KSL/Total level (0x40 to 0x55)                                     */
/* ------------------------------------------------------------------ */
#define OPL_REG_KSL_LEVEL		0x40
#define   OPL_KSL_MASK			    0xC0	/* Envelope scaling bits */
#define   OPL_TOTAL_LEVEL_MASK	0x3F	/* Strength (volume) of OP */

/* ------------------------------------------------------------------ */
/* Attack / Decay rate (0x60 to 0x75)                                 */
/* ------------------------------------------------------------------ */
#define OPL_REG_ATTACK_DECAY  0x60
#define   OPL_ATTACK_MASK       0xF0
#define   OPL_DECAY_MASK		    0x0F

/* ------------------------------------------------------------------ */
/* Sustain level / Release rate (0x80 to 0x95)                        */
/* ------------------------------------------------------------------ */
#define OPL_REG_SUSTAIN_RELEASE	0x80
#define   OPL_SUSTAIN_MASK		    0xF0
#define   OPL_RELEASE_MASK		    0x0F

/* ------------------------------------------------------------------ */
/* Wave select (0xE0 to 0xF5)                                         */
/* ------------------------------------------------------------------ */
#define OPL_REG_WAVE_SELECT		0xE0
#define   OPL_WAVE_SELECT_MASK		0x07

/* ------------------------------------------------------------------ */
/* Offsets to the register banks for voices. Just add to the voice    */
/* number to get the register number.                                 */
/*                                                                    */                      
/* F-Number low bits (0xA0 to 0xA8).                                  */
/* ------------------------------------------------------------------ */
#define OPL_REG_FNUM_LOW		0xA0

/* ------------------------------------------------------------------ */
/* F-number high bits / Key on / Block (octave) (0xB0 to 0xB8)     */
/* ------------------------------------------------------------------ */
#define OPL_REG_KEYON_BLOCK		0xB0
#define	  OPL_KEYON_BIT		      0x20
#define	  OPL_BLOCKNUM_MASK		  0x1C
#define   OPL_BLOCK_SHIFT           2
#define   OPL_FNUM_HIGH_MASK		0x03

/* ------------------------------------------------------------------ */
/* Feedback / Connection (0xc0 to 0xc8)                               */
/*                                                                    */
/* These registers have two new bits when the OPL-3 mode is selected. */
/* These bits controls connecting the voice to the stereo channels.   */
/* For 4 OP voices this bit is defined in the second half of the      */
/* voice (add 3 to the register offset).                              */
/*                                                                    */
/* For 4 OP voices the connection bit is used in the both halves      */
/* (gives 4 ways to connect the operators).                           */
/* ------------------------------------------------------------------ */
#define OPL_REG_FEEDBACK_CONNECTION	0xC0
#define   OPL_FEEDBACK_MASK		        0x0E	/* Valid just for 1st OP of a voice */
#define   OPL_CONNECTION_BIT		      0x01
/*
 *    In the 4 OP mode there are four possible configurations how the
 *      operators can be connected together (in 2 OP modes there is just
 *      AM or FM). The 4 OP connection mode is defined by the rightmost
 *      bit of the FEEDBACK_CONNECTION (0xC0-0xC8) on the both halves.
 *
 *      First half      Second half     Mode
 *
 *                                       +---+
 *                                       v   |
 *      0               0               >+-1-+--2--3--4-->
 *
 *
 *                                      
 *                                       +---+
 *                                       |   |
 *      0               1               >+-1-+--2-+
 *                                                |->
 *                                      >--3----4-+
 *                                      
 *                                       +---+
 *                                       |   |
 *      1               0               >+-1-+-----+
 *                                                 |->
 *                                      >--2--3--4-+
 *
 *                                       +---+
 *                                       |   |
 *      1               1               >+-1-+--+
 *                                              |
 *                                      >--2--3-+->
 *                                              |
 *                                      >--4----+
 */

 /* ------------------------------------------------------------------ */
 /* OPL 3 stereo control register and bits                             */
 /* ------------------------------------------------------------------ */
#define   OPL_STEREO_BITS		0x30	/* OPL 3 and 4 only */
#define     OPL_VOICE_TO_LEFT		0x10
#define     OPL_VOICE_TO_RIGHT	0x20

/* ------------------------------------------------------------------ */
/* OPL 4 wave table control registers                                 */
/* ------------------------------------------------------------------ */
#define OPL_WAVE_DEVICE                   0x02   /* OPL 4 only */
#define     OPL_DEVICE_ID_MASK            0xE0
#define     OPL_WAVE_TABLE_HEADER_MASK    0x1C
#define     OPL_MEMORY_TYPE _BIT          0x02
#define     OPL_MEMORY_ACCESS_MODE_BIT    0x01

#define OPL_WAVE_MISC                     0x68   /* OPL 4 only */
#define     OPL_KEY_ON                    0x80
#define     OPL_DAMP                      0x40
#define     OPL_LFO_RESET                 0x20
#define     OPL_OUTPUT_CHANNEL            0x10
#define     OPL_PAN_POT_MASK              0x0F

/* OPL4 wave voice registers; add the voice number (0-23) to each base. */
#define OPL_WAVE_TONE_NUMBER              0x08
#define     OPL4_TONE_NUMBER_BIT8          0x01

#define OPL_WAVE_F_NUMBER                 0x20
#define     OPL4_F_NUMBER_LOW_MASK         0xFE
#define     OPL4_F_NUMBER_HIGH_MASK        0x07

#define OPL_WAVE_OCTAVE                   0x38
#define     OPL4_OCTAVE_MASK               0xF0

#define OPL_WAVE_LEVEL                    0x50
#define     OPL4_LEVEL_DIRECT_BIT          0x01
#define     OPL4_LEVEL_MASK                0xFE

#define OPL_WAVE_ATTACK_DECAY1            0x98

#define OPL_WAVE_LEVEL_DECAY2             0xB0

#define OPL_WAVE_RELEASE_CORRECTION       0xC8

#define OPL_WAVE_TREMOLO                  0xE0

#define OPL_WAVE_LFO_VIBRATO              0x80
#define     OPL4_VIBRATO_DEPTH_MASK        0x07

/* ------------------------------------------------------------------- */
/* OPL 4 wave memory control registers                                 */              
/* ------------------------------------------------------------------- */
#define OPL_WAVE_MEMORY_ADDRESS_HIGH 0x03     /* OPL 4 only */
#define OPL_WAVE_MEMORY_ADDRESS_MID  0x04     /* OPL 4 only */
#define OPL_WAVE_MEMORY_ADDRESS_LOW  0x05     /* OPL 4 only */
#define OPL_WAVE_MEMORY_DATA         0x06     /* OPL 4 only */

/* ------------------------------------------------------------------ */
/* OPL 4 wave mixing control registers                                */
/* ------------------------------------------------------------------ */
#define OPL_WAVE_MIXING_CONTROL_FM   0xF8     /* OPL 4 only */
#define OPL_WAVE_MIXING_CONTROL_PCM  0xF9     /* OPL 4 only */

/* ------------------------------------------------------------------ */
/* Status register bits                                               */
/* ------------------------------------------------------------------ */
#define     OPL_STATUS_BUSY_BIT    0x01
#define     OPL_STATUS_LD_BIT      0x02    /* OPL4 only */
#define     OPL_STATUS_BUF_RDY_BIT 0x08    /* MSX-AUDIO only*/
#define     OPL_STATUS_FT1_BIT     0x40
#define     OPL_STATUS_FT2_BIT     0x20
#define     OPL_STATUS_IRQ_BIT     0x80

/* ------------------------------------------------------------------ */
/* MSX-AUDIO ADPCM control registers and bits                         */
/* ------------------------------------------------------------------ */
#define OPL_ADPCM_CONTROL 0x07    /* MSX-AUDIO only */
#define     OPL_ADPCM_RESET_BIT 0x01
#define     OPL_ADPCM_START_BIT 0x80

#define OPL_ADPCM_DATA    0x0F    /* MSX-AUDIO only */

/* ------------------------------------------------------------------ */
/* OPL F-number values for semitones
 * ------------------------------------------------------------------ */
static const uint16_t OPL_NOTE_FREQUENCIES[13] =
{
  343, 363, 385, 408, 432, 458, 485, 514, 544, 577, 611, 647, 686
};

/* ------------------------------------------------------------------ */
/* OPL operator offsets for the nine melodic channels.
 * ------------------------------------------------------------------ */
static const uint8_t OPL_OPERATOR_OFFSET[OPL_1_FM_CHANNELS] =
{
  0x00, 0x01, 0x02, 0x08, 0x09, 0x0A, 0x10, 0x11, 0x12
};

#endif /* __OPL_H */