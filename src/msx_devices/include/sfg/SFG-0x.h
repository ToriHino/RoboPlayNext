/*
 * SFG-0x.h - Driver for the Yamaha SFG-05 and SFG-01 devices.
 *
 * The Yamaha SFG-05 and SFG-01 are MSX sound expansions featuring a Yamaha YM2151 (OPM) chip.
 * Next to that they also feature a MIDI interface to drive MIDI devices but this is not supported by this driver.
 */

#ifndef __SFG_0X_H
#define __SFG_0X_H

#include <stdbool.h>
#include <stdint.h>

#define SFG_STATUS_REGISTER  0x3FF1
#define SFG_ADDRESS_REGISTER 0x3FF0
#define SFG_DATA_REGISTER    0x3FF1

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
bool sfg_present(void);
char *sfg_description(void);

void sfg_reset(void);

uint8_t sfg_read_status_register(void);
void sfg_write_register(const uint8_t reg, const uint8_t value);

#endif /* __SFG_0X_H */