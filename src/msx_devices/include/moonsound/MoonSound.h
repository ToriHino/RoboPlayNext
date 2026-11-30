/*
 * MoonSound.h - Driver for the MoonSoft MoonSound and compatible devices
 *
 * MoonSound is a MSX sound expansion featuring a Yamaha YMF278B (OPL4) FM/Wave chip.
 * 
 * The OPL4 exposes two interfaces:
 *   - FM synthesis: two register arrays (array 0 and array 1)
 *   - Wave playback: a separate register array
 */

#ifndef __MOONSOUND_H
#define __MOONSOUND_H

#include <stdbool.h>
#include <stdint.h>

#define MOONSOUND_DESCRIPTION "MoonSound"

/* ------------------------------------------------------------------ */
/* I/O port definitions                                               */
/*                                                                    */
/* FM registers are split across two arrays (0xC4–0xC7).              */
/* Wave registers are accessed via the separate 0x7E/0x7F port pair.  */
/* ------------------------------------------------------------------ */
static __sfr __at 0xC4 moonsound_status_reg;

static __sfr __at 0xC4 moonsound_fm_reg_array_0;
static __sfr __at 0xC5 moonsound_fm_data_array_0;
static __sfr __at 0xC6 moonsound_fm_reg_array_1;
static __sfr __at 0xC7 moonsound_fm_data_array_1;

static __sfr __at 0x7E moonsound_wave_reg;
static __sfr __at 0x7F moonsound_wave_data;

/* ------------------------------------------------------------------ */
/* Operating mode of the OPL4 chip.                                   */
/* ------------------------------------------------------------------ */
typedef enum
{
  OPL_MODE_OPL2 = 0,
  OPL_MODE_OPL3 = (1 << 0),
  OPL_MODE_OPL4 = (1 << 0) + (1 << 1),
} OPL_MODE;

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
bool moonsound_present(void);

void moonsound_reset(void);
void moonsound_reset_timer_flag(void);
void moonsound_set_timer(const uint16_t deci_hz);
void moonsound_stop_timer(void);

void moonsound_set_opl_mode(const OPL_MODE mode);

uint8_t moonsound_read_status_register(void);
void    moonsound_write_fm_register_array_0(const uint8_t reg, const uint8_t value);
uint8_t moonsound_read_fm_register_array_0(const uint8_t reg);
void    moonsound_write_fm_register_array_1(const uint8_t reg, const uint8_t value);
uint8_t moonsound_read_fm_register_array_1(const uint8_t reg);

void moonsound_write_wave_register(const uint8_t reg, const uint8_t value);
uint8_t moonsound_read_wave_register(const uint8_t reg);
void moonsound_write_wave_data(const uint8_t *const data, const uint16_t size);

void moonsound_stereo_init(void);
void moonsound_write_fm_stereo(const uint8_t reg, const uint8_t value);

void moonsound_percussion_to_wave_init(void);
void moonsound_write_percussion_to_wave(const uint8_t drums);

void moonsound_write_fm_opl2(const uint8_t reg, const uint8_t value);

void moonsound_adpcm_reset(void);
void moonsound_write_adpcm(const uint8_t reg, const uint8_t value);
void moonsound_write_adpcm_data(const uint8_t *const data, const uint16_t size);
void moonsound_set_adpcm_sample_table(const uint16_t *start_stop, uint8_t count);

void moonsound_sid_reset(void);
void moonsound_sid_silence(void);
void moonsound_write_sid_register_stub(const uint8_t reg, const uint8_t value);
uint8_t moonsound_read_sid_register_stub(const uint8_t reg);

#endif /* __MOONSOUND_H */