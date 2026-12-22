/*
 * Darky.h - Driver for SuperSoniqs Darky
 *
 * Darky is a MSX sound expansion featuring two MicroChip Technology AY8930 (ePSG) chips.
 */

#ifndef __DARKY_H
#define __DARKY_H

#include <stdbool.h>
#include <stdint.h>

#define DARKY_DESCRIPTION "Darky"

/* ------------------------------------------------------------------ */
/* I/O port definitions.                                              */
/* ------------------------------------------------------------------ */
static __sfr __at 0x44 darky_epsg1_index_port;
static __sfr __at 0x45 darky_epsg1_write_port;
static __sfr __at 0x46 darky_epsg1_read_port;

static __sfr __at 0x4c darky_epsg2_index_port;
static __sfr __at 0x4d darky_epsg2_write_port;
static __sfr __at 0x4e darky_epsg2_read_port;

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
bool darky_present(void);

void darky_reset(void);

void    darky_epsg1_write_register(const uint8_t reg, const uint8_t value);
uint8_t darky_epsg1_read_register(const uint8_t reg);

void    darky_epsg2_write_register(const uint8_t reg, const uint8_t value);
uint8_t darky_epsg2_read_register(const uint8_t reg);

#endif /* __DARKY_H */