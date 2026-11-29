/*
 * MoonSound_adpcm_internal.h - shared between the resident ADPCM code in
 * MoonSound.c (page 0) and the load-time code in MoonSound_adpcm_load.c
 * (CODE_PAGE_1). The resident part owns all state.
 */

#ifndef __MOONSOUND_ADPCM_INTERNAL_H
#define __MOONSOUND_ADPCM_INTERNAL_H

#include <stdint.h>
#include <stdbool.h>

#include "opl.h"

/* Value of OPL_WAVE_DEVICE (reg 0x02): normal sound generation, and the same with
 * the memory access bit set (wave section silent, memory accessible) */
#define MOONSOUND_WAVE_SOUND_GENERATION   0x10
#define MOONSOUND_WAVE_MEMORY_ACCESS      (MOONSOUND_WAVE_SOUND_GENERATION | OPL_MEMORY_ACCESS_MODE_BIT)

/* Wave RAM layout */
#define MOONSOUND_ADPCM_RAM_BASE          0x200000UL
#define MOONSOUND_ADPCM_RAM_END           0x220000UL                       /* 128 KB MoonSound RAM */
#define MOONSOUND_ADPCM_HEADER_SLOTS      32
#define MOONSOUND_ADPCM_HEADER_SIZE       12
#define MOONSOUND_ADPCM_DATA_BASE         (MOONSOUND_ADPCM_RAM_BASE + 384UL * 12UL)  /* same as OPL_WAVE_ADDRESS in mbm/mod */
#define MOONSOUND_ADPCM_FIRST_TONE        384                              /* first tone served from RAM headers */

/* ADPCM input bytes decoded per memory access (64 PCM bytes on the stack) */
#define MOONSOUND_ADPCM_CHUNK             32

/* State owned by MoonSound.c */
extern uint32_t g_adpcm_write_pos;      /* decoded bytes, relative to MOONSOUND_ADPCM_DATA_BASE */
extern uint16_t g_adpcm_yn;             /* decoder accumulator, offset binary                   */
extern uint16_t g_adpcm_step;           /* decoder step size                                    */
extern uint8_t  g_adpcm_slots_used;
extern uint16_t g_adpcm_slot_start[MOONSOUND_ADPCM_HEADER_SLOTS];
extern uint16_t g_adpcm_slot_stop[MOONSOUND_ADPCM_HEADER_SLOTS];

void moonsound_write_wave_register_internal(const uint8_t reg, const uint8_t value);

#endif /* __MOONSOUND_ADPCM_INTERNAL_H */