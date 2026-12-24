/*
 * SFG-0x.h - Driver for the Yamaha SFG-05 and SFG-01 devices.
 *
 * The Yamaha SFG-05 and SFG-01 are MSX sound expansions featuring a Yamaha YM2151 (OPM) chip, the
 * SFG-05 Mark II features the Yamaha YM2164 (OPP) chip.
 * Next to that they also feature a MIDI interface to drive MIDI devices but this is not supported
 * by this driver.
 */

#ifndef __SFG_0X_H
#define __SFG_0X_H

#include <stdbool.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Device description                                                 */
/* ------------------------------------------------------------------ */
#define SFG_DESCRIPTION "SFG-01/05"

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
bool sfg_present(void);

void sfg_reset(void);
void sfg_reset_timer_flag(void);
void sfg_set_timer(const uint16_t deci_hz);
void sfg_stop_timer(void);

uint8_t sfg_read_status_register(void);
void    sfg_write_register(const uint8_t reg, const uint8_t value);

typedef enum
{
  SFG_CHIP_UNKNOWN = 0,
  SFG_CHIP_OPM,
  SFG_CHIP_OPP
} sfg_chip_t;

sfg_chip_t sfg_detect_chip(void);

#endif /* __SFG_0X_H */