/*
 * opm.h - OPM (YM2151) register definitions
 *
 * Register numbers and masks shared by OPM players and devices.
 */

#ifndef __OPM_H
#define __OPM_H

#define OPM_FM_CHANNELS 8
#define OPM_OPERATOR_SLOTS 32

/* Global registers. */
#define OPM_REG_TEST                         0x01
#define OPM_REG_KEY_ON                       0x08
#define OPM_REG_NOISE                        0x0F
#define OPM_REG_TIMER_CONTROL                0x14
#define OPM_REG_LFO_FREQUENCY                0x18
#define OPM_REG_PMD_AMD                      0x19
#define OPM_REG_CONTROL_LFO_WAVEFORM         0x1B

/* Timer registers*/
#define OPM_REG_CLKA1   0x10
#define OPM_REG_CLKA2   0x11
#define OPM_REG_CLKB    0x12
#define OPM_REG_TIMER   0x14

/* Timer masks */
#define OPM_LOAD_A        0x01
#define OPM_LOAD_B        0x02
#define OPM_IRQEN_A       0x04
#define OPM_IRQEN_B       0x08
#define OPM_RESET_A       0x10
#define OPM_RESET_B       0x20
#define OPM_STATUS_MASK   0x03            /* timer A | timer B flags */


/* Channel registers; add the channel number. */
#define OPM_REG_FEEDBACK_CONNECTION          0x20
#define OPM_REG_KEY_CODE                     0x28
#define OPM_REG_KEY_FRACTION                 0x30
#define OPM_REG_PMS_AMS_PAN                  0x38

/* Operator registers; add the operator-slot number. */
#define OPM_REG_DETUNE_MULTIPLE              0x40
#define OPM_REG_TOTAL_LEVEL                  0x60
#define OPM_REG_KEY_SCALE_ATTACK_RATE        0x80
#define OPM_REG_AMS_DECAY1_RATE              0xA0
#define OPM_REG_DETUNE2_DECAY2_RATE          0xC0
#define OPM_REG_DECAY1_LEVEL_RELEASE_RATE    0xE0

/* OPM register masks and control bits. */
#define OPM_KEY_CODE_MASK                    0x07
#define OPM_KEY_FRACTION_MASK                0xF0
#define OPM_KEY_FRACTION_SHIFT               1
#define OPM_KEY_ON_CHANNEL_MASK              0xF0
#define OPM_CHANNEL_FEEDBACK_MASK            0x3F
#define OPM_CHANNEL_PAN_MASK                 0xC0
#define OPM_PAN_LEFT_FLAG                    0x80
#define OPM_PAN_RIGHT_FLAG                   0x40
#define OPM_STATUS_BUSY                      0x80
#define OPM_TEST_LFO_PHASE_RESET             0x02
#define OPM_PMD_AMD_AMD_RESET                0x00
#define OPM_PMD_AMD_PMD_RESET                0x80
#define OPM_AMD_ENABLE                       0x10
#define OPM_PMD_ENABLE                       0xA8
#define OPM_LFO_WAVEFORM_TRIANGLE            0x02
#define OPM_TOTAL_LEVEL_MAX                  0x7F

#endif /* __OPM_H */
