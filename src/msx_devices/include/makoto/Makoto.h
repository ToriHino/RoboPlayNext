/*
 * Makoto.h - Driver for Makoto by Supersoniqs 
 *
 * Makoto is a MSX sound expansion featuring a Yamaha YM2608 (OPNA) FM/SSG/ADPCM chip.
 * 
 * The Makoto exposes the YM2608 through four consecutive MSX I/O ports:
 *   0x14: status 0 / address 0
 *   0x15: SSG, common, and FM data (bank 0)
 *   0x16: status 1 / address 1
 *   0x17: ADPCM and FM data (bank 1)
 */

#ifndef __MAKOTO_H
#define __MAKOTO_H

#include <stdbool.h>
#include <stdint.h>

#define MAKOTO_DESCRIPTION "Makoto"

/* YM2608 I/O ports. */
static __sfr __at 0x14 makoto_status_0;
static __sfr __at 0x14 makoto_address_0;
static __sfr __at 0x15 makoto_data_0;
static __sfr __at 0x16 makoto_status_1;
static __sfr __at 0x16 makoto_address_1;
static __sfr __at 0x17 makoto_data_1;

/* Register-bank selectors for makoto_write_register(). */
#define MAKOTO_BANK_0 0
#define MAKOTO_BANK_1 1

/* YM2608 status 0. */
#define MAKOTO_STATUS_BUSY       0x80
#define MAKOTO_STATUS_TIMER_A    0x01
#define MAKOTO_STATUS_TIMER_B    0x02

/* YM2608 identification value returned by address 0xFF on bank 0. */
#define MAKOTO_DEVICE_ID         0x01

/* ------------------------------------------------------------------ */
/* Detection and initialization                                       */
/* ------------------------------------------------------------------ */

/* Probe the YM2608 identification register and cache availability. */
bool makoto_present(void);

/* Detect and initialize the Makoto. Returns false if no YM2608 is found. */
bool makoto_init(void);

/* True after a successful makoto_present() or makoto_init(). */
bool makoto_is_available(void);

/* Stop voices and put the sound generators into a quiet initial state. */
void makoto_reset(void);

/* ------------------------------------------------------------------ */
/* Low-level register access                                          */
/* ------------------------------------------------------------------ */

/*
 * Write a YM2608 register.
 *
 * bank 0: SSG, common registers, rhythm, FM channels 1-3.
 * bank 1: ADPCM registers, FM channels 4-6.
 *
 * The function waits for the YM2608 busy flag before each bus write.
 */
void makoto_write_register(const uint8_t bank, const uint8_t reg, const uint8_t value);

/* Read the two status ports. */
uint8_t makoto_read_status_register_0(void);
uint8_t makoto_read_status_register_1(void);

/* Read SSG register 0x00-0x0F. */
uint8_t makoto_read_ssg_register(const uint8_t reg);

/* ------------------------------------------------------------------ */
/* Convenience accessors                                              */
/* ------------------------------------------------------------------ */

void makoto_write_fm_register(const uint8_t bank, const uint8_t reg, const uint8_t value);
void makoto_write_ssg_register(const uint8_t reg, const uint8_t value);
void makoto_write_adpcm_register(const uint8_t reg, const uint8_t value);

/*
 * Stream bytes to the ADPCM data register (bank 1, register 0x08).
 * The caller must first configure the YM2608 ADPCM memory-write mode.
 */
void makoto_write_adpcm_data(const uint8_t *const data, const uint16_t size);

#endif /* __MAKOTO_H */
