#ifndef __DOS2_MAPPER_H
#define __DOS2_MAPPER_H

/*==============================================================================
 * dos2_mapper.h  —  MSX-DOS 2.x mapper support
 *
 * By RoboSoft (c) 2026.  Released under the MIT License.
 *
 * Target  : MSX-DOS 2.x
 * Compiler: SDCC 4.2+  with default __sdcccall(1) calling convention
 *           (first introduced in SDCC 4.1.12)
 *
 * Usage:
 *   #include "dos2_mapper.h"
 *
 *   Assemble the companion file and link:
 *     sdasz80 -o dos2_mapper.rel dos2_mapper.z80
 *     sdcc -mz80 main.c dos2_mapper.rel -o main.ihx
 *
 * ---------------------------------------------------------------------------
 * __sdcccall(1) register assignments:
 *
 *   Signature                  Arg registers    Notes
 *   ─────────────────────────  ───────────────  ────────────────────────────
 *   f(uint8_t)                 A
 *   f(uint16_t)                HL
 *   f(uint8_t,  uint8_t)       A, L
 *   f(uint16_t, uint16_t)      HL, DE
 *   f(uint8_t,  uint16_t)      A, DE            8-bit first → both in regs
 *   f(uint16_t, uint8_t)       HL, stack (!)    8-bit second → pushed!
 *
 *   return uint8_t             A
 *   return uint16_t            DE
 *   return uint32_t            HL, DE
 * ---------------------------------------------------------------------------
 * dos2_mapper_handle_t layout:
 *
 *   bits 15..8 = MSX slot ID (FxxxSSPP)
 *   bits  7..0 = 16 KiB mapper segment number
 *
 * The slot ID is the value required by the MSX BIOS ENASLT/RDSLT
 * slot routines. It is NOT a mapper segment number.
 * ---------------------------------------------------------------------------
 *============================================================================*/

#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Handle type                                                        */
/* ------------------------------------------------------------------ */
typedef uint16_t dos2_mapper_handle_t;

#define MAPPER_INVALID ((dos2_mapper_handle_t) 0xffff)

#define MAPPER_SLOT(handle) ((uint8_t) (((dos2_mapper_handle_t) (handle)) >> 8))

#define MAPPER_SEGMENT(handle) ((uint8_t) ((dos2_mapper_handle_t) (handle)))

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */

/*
 * Initialization/shutdown.
 *
 * dos2_mapper_init() obtains the DOS2 mapper jump table. It returns
 * non-zero when mapper support is available.
 *
 * dos2_mapper_shutdown() only drops the library's initialized state.
 * MSX-DOS2 itself restores the transient program's paging state when
 * the program terminates, so the library does not blindly restore
 * page mappings (doing so could page out the current stack).
 *
 * If a caller needs to restore a mapping during execution, save the
 * handle returned by mapper_get_p1()/mapper_get_p2() and explicitly
 * map it again after ensuring that code/stack are safe for that page.
 *
 * Allocated user segments are intentionally NOT explicitly freed:
 * DOS2 owns their lifetime and will release them automatically when
 * the transient program terminates. Explicitly call mapper_free()
 * when a segment is no longer needed.
 */
uint8_t dos2_mapper_init(void) __sdcccall(1);
void    dos2_mapper_shutdown(void);

/*
 * Allocate/free.
 *
 * dos2+mapper_alloc() asks DOS2 to allocate a USER segment from all
 * available mapper slots (B=20h). The returned handle contains
 * the actual mapper slot ID returned by DOS2 and the segment.
 *
 * User segments are automatically released by DOS2 when the
 * transient program terminates.
 */
dos2_mapper_handle_t dos2_mapper_alloc(void) __sdcccall(1);
uint8_t              dos2_mapper_free(dos2_mapper_handle_t handle) __sdcccall(1);

/*
 * Direct page mapping.
 *
 * These functions select the mapper's slot for the requested page
 * using ENASLT and then call the DOS2 PUT_Pn mapper routine.
 *
 * IMPORTANT:
 *
 *   dos2_mapper_put_p1() must not be used while the executing code or
 *   stack is in page 1.
 *
 *   dos2_mapper_put_p2() must not be used while the executing code or
 *   stack is in page 2.
 *
 * The selected slot/segment remains active after the call.
 */
void dos2_mapper_put_p1(dos2_mapper_handle_t handle) __sdcccall(1);
void dos2_mapper_put_p2(dos2_mapper_handle_t handle) __sdcccall(1);

/*
 * Return the current page mapping as a 16-bit handle.
 *
 * The segment number comes from DOS2 GET_Pn.
 * The slot ID is determined from the MSX slot-selection state,
 * without reading the mapper registers.
 *
 * Page 0 has the usual restriction that its BIOS/DOS entry area
 * must still be visible when mapper_get_p0() is called.
 */
dos2_mapper_handle_t dos2_mapper_get_p0(void) __sdcccall(1);
dos2_mapper_handle_t dos2_mapper_get_p1(void) __sdcccall(1);
dos2_mapper_handle_t dos2_mapper_get_p2(void) __sdcccall(1);

/*
 * Return information about detected and used memory segments
 */
uint16_t dos2_mapper_get_total_segments(void) __sdcccall(1);
uint16_t dos2_mapper_get_free_segments(void) __sdcccall(1);
uint8_t  dos2_mapper_get_primary_slot(void) __sdcccall(1);
uint8_t  dos2_mapper_get_primary_free_segments(void) __sdcccall(1);

#endif /* __DOS2_MAPPER_H */