/*==============================================================================
 * vdp_text80.h  —  MSX SCREEN 0 / WIDTH 80 (TEXT2) fast text routines
 *
 * By RoboSoft (c) 2026.  Released under the MIT License.
 *
 * Target  : MSX2 or better  (V9938 / V9958 VDP required for TEXT2)
 * Compiler: SDCC 4.2+  with default __sdcccall(1) calling convention
 *           (first introduced in SDCC 4.1.12)
 *
 * Usage:
 *   #include "vdp_text80.h"
 *
 *   Assemble the companion file and link:
 *     sdasz80 -o vdp_text80.rel vdp_text80.z80
 *     sdcc -mz80 main.c vdp_text80.rel -o main.ihx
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
 * ---------------------------------------------------------------------------
 *============================================================================*/

#ifndef __VDP_TEXT80_H
#define __VDP_TEXT80_H

#include <stdint.h>

/*----------------------------------------------------------------------------
 * vdp_init80 — initialise SCREEN 0 WIDTH 80 (TEXT2) via BIOS INITXT
 *
 * Sets LINL40 (0xF3AE) to 80 and calls INITXT through CALSLT (interslot),
 * which works correctly under both MSX-DOS (banked ROM) and plain ROM.
 * Call once at startup before using any other function in this library.
 *--------------------------------------------------------------------------*/
void vdp_init80(void) __sdcccall(1);

/*----------------------------------------------------------------------------
 * vdp_set_colors — set the text color attributes
 *
 *   attr : 16-bit Attribute
 *     F E D C B A 9 8 - 7 6 5 4 3 2 1 0
 *     F F F F B B B B - f f f f b b b b
 *   Values:
 *     ffff foreground color (0-15)
 *     bbbb background color (0-15)
 *     FFFF foreground blink color (0-15)
 *     BBBB background blink color (0-15) *
 *
 * Register assignment (__sdcccall(1), single uint16_t):
 *   attr → HL
 *--------------------------------------------------------------------------*/
void vdp_set_colors(uint16_t attr) __sdcccall(1);

/*----------------------------------------------------------------------------
 * vdp_fill_attribute — set or clear the blink attribute of a run of cells
 *
 *   len : number of cells to change (0 = no-op; max 255)
 *   pos : index of the first cell = row * 80 + col (0 – 1919)
 *
 * The blink flag is encoded into pos: if bit 15 of pos is set, blink is
 * enabled for the cells, otherwise it is cleared.  This avoids a third
 * argument spilling to the stack.  pos + len must not exceed 1920.
 *
 * Works on whole blink-table bytes (8 cells each): at most two
 * read-modify-writes (partial first / last byte) plus plain byte writes, so
 * an 80-cell row costs about 600 cycles.
 *
 * Register assignment (__sdcccall(1), uint8_t then uint16_t):
 *   len → A,  pos → DE
 *--------------------------------------------------------------------------*/
void vdp_fill_attribute(uint8_t len, uint16_t pos) __sdcccall(1);

/*----------------------------------------------------------------------------
 * vdp_cls — clear the TEXT2 screen
 *
 * Fills all 80 × 24 = 1920 name-table cells with ASCII space (0x20) and
 * clears the 240-byte blink table.  Uses a tight OUT (C),A / DJNZ loop
 * (25 cycles between VDP writes, 41 at each group-of-8 boundary, safely above
 * the 20-cycle TEXT2 minimum) with no RAM buffer required.
 *
 * Leaves the cursor at home: the VDP write pointer is armed at the start of
 * the name table, so a following vdp_putch / vdp_print / vdp_hline without a
 * vdp_locate writes to the top-left corner.
 *--------------------------------------------------------------------------*/
void vdp_cls(void) __sdcccall(1);

/*----------------------------------------------------------------------------
 * vdp_locate — move the VRAM write location to (col, row)
 *
 *   col : 0 – 79   (left = 0)
 *   row : 0 – 23   (top = 0)
 *
 * Computes VRAM address = row × 80 + col, stores it internally (vdp_vline
 * starts from it), and arms the VDP write pointer.  Subsequent vdp_putch /
 * vdp_print / vdp_hline calls write starting at this position and continue
 * at the VDP auto-incremented pointer.
 *
 * Register assignment (__sdcccall(1), two uint8_t):
 *   row → L,  col → A
 *--------------------------------------------------------------------------*/
void vdp_locate(uint8_t col, uint8_t row) __sdcccall(1);

/*----------------------------------------------------------------------------
 * vdp_putch — write a single character at the current location
 *
 *   ch : character to write (0 – 255)
 *
 * Writes a single character to VRAM at the current location
 *
 * Register assignment (__sdcccall(1), single uint8_t):
 *   ch → A
 *--------------------------------------------------------------------------*/
void vdp_putch(uint8_t ch) __sdcccall(1);

/*----------------------------------------------------------------------------
 * vdp_write_byte — write a single byte to a given VRAM address
 *
 *   ch : byte value to write (0 – 255)
 *   vram_addr : VRAM address to write to (0 – 0x3FFF)
 *
 * Writes a single byte to the specified VRAM address (it does not use or
 * change the cursor set by vdp_locate).
 *
 * Register assignment (__sdcccall(1), uint8_t then uint16_t):
 *   ch → A, vram_addr → DE
 *--------------------------------------------------------------------------*/
void vdp_write_byte(uint8_t ch, uint16_t vram_addr) __sdcccall(1);

/*----------------------------------------------------------------------------
 * vdp_ram_to_vram — copy a block of data from RAM to VRAM at given address
 *
 *   vram_addr : VRAM address to write to (0 – 0x3FFF)
 *   source    : pointer to source data in RAM
 *   len       : number of bytes to copy (0 = no-op; max 65535)
 *
 * Uses a tight OTIR reload-loop (~21 cycles/byte), satisfying the TEXT2
 * 20-cycle VDP minimum.  The source data can be in ROM or RAM.
 *
 * Register assignment (__sdcccall(1), three args):
 *  vram_addr → HL,  source → DE, len → from stack
 *--------------------------------------------------------------------------*/
void vdp_ram_to_vram(uint16_t vram_addr, const uint8_t *source, uint16_t len) __sdcccall(1);

/*----------------------------------------------------------------------------
 * vdp_hline — write a horizontal line of characters at the current location
 *
 *   len : number of characters to write (0 = no-op; max 255)
 *   ch  : character to write (0 – 255)
 *
 * Uses a tight OUT (n),A / DJNZ loop (24 cycles between VDP writes, safely
 * above the 20-cycle TEXT2 minimum).
 *
 * Register assignment (__sdcccall(1), two uint8_t):
 *   len → A,  ch → L
 *--------------------------------------------------------------------------*/
void vdp_hline(uint8_t len, uint8_t ch) __sdcccall(1);

/*----------------------------------------------------------------------------
 * vdp_vline — write a vertical line of characters, starting at the location
 *              of the last vdp_locate
 *
 * Unlike vdp_putch / vdp_print / vdp_hline, which continue at the VDP
 * auto-incremented pointer, vdp_vline always starts at the position given to
 * the last vdp_locate, whatever was written since.  The cursor is not
 * changed.  The caller keeps row + len <= 24.
 *
 *   len : number of characters to write (0 = no-op; max 255)
 *   ch  : character to write (0 – 255)
 *
 * Register assignment (__sdcccall(1), two uint8_t):
 *   len → A,  ch → L
 *--------------------------------------------------------------------------*/
void vdp_vline(uint8_t len, uint8_t ch) __sdcccall(1);

/*----------------------------------------------------------------------------
 * vdp_print — write a counted string at the current location
 *
 *   len : number of bytes to write (0 = no-op; max 255)
 *   s   : pointer to character data (RAM or ROM)
 *
 * Uses OTIR (~21 cycles/byte), satisfying the TEXT2 20-cycle VDP minimum.
 *
 * Register assignment (__sdcccall(1), uint8_t then uint16_t):
 *   len → A,  s → DE
 *--------------------------------------------------------------------------*/
void vdp_print(uint8_t len, const char *s) __sdcccall(1);

/*----------------------------------------------------------------------------
 * vdp_print_uint — print a 16-bit unsigned integer as decimal text
 *
 *   value : 0 – 65535
 *
 * Prints the decimal representation at the current cursor position
 * (set with vdp_locate beforehand).  Leading zeros are suppressed.
 * Zero itself prints as "0".  Output is 1–5 characters wide.
 *
 * Algorithm: successive subtraction of powers of 10 (no division).
 * The five digit positions are unrolled; a shared _pu_digit subroutine
 * handles leading-zero suppression.  The units digit is always emitted.
 *
 * Register assignment (__sdcccall(1), single uint16_t):
 *   value -> HL
 *
 * Example:
 *   vdp_locate(5, 0);
 *   vdp_print_uint(score);      // prints e.g. "12345"
 *--------------------------------------------------------------------------*/
void vdp_print_uint(uint16_t value) __sdcccall(1);

/*----------------------------------------------------------------------------
 * VDP_PRINT_AT — convenience macro: locate then print a string literal
 *
 * Example:
 *   VDP_PRINT_AT(2, 10, 13, "Hello, MSX!");
 *--------------------------------------------------------------------------*/
#define VDP_PRINT_AT(col, row, len, str)                                                           \
  do                                                                                               \
  {                                                                                                \
    vdp_locate((col), (row));                                                                      \
    vdp_print((len), (str));                                                                       \
  } while (0)

/*----------------------------------------------------------------------------
 * VDP_HLINE_AT — convenience macro: locate then draw a horizontal line
 *
 * Example:
 *   VDP_HLINE_AT(2, 10, 13, '\x17');
 *--------------------------------------------------------------------------*/
#define VDP_HLINE_AT(col, row, len, ch)                                                            \
  do                                                                                               \
  {                                                                                                \
    vdp_locate((col), (row));                                                                      \
    vdp_hline((len), (ch));                                                                        \
  } while (0)

/*----------------------------------------------------------------------------
 * VDP_VLINE_AT — convenience macro: locate then draw a vertical line
 *
 * Example:
 *   VDP_VLINE_AT(2, 10, 13, '\x16');
 *--------------------------------------------------------------------------*/
#define VDP_VLINE_AT(col, row, len, ch)                                                            \
  do                                                                                               \
  {                                                                                                \
    vdp_locate((col), (row));                                                                      \
    vdp_vline((len), (ch));                                                                        \
  } while (0)

/*----------------------------------------------------------------------------
 * VDP_FILL_ATTR_BLINK — convenience macro: fill attributes with blink enabled
 *
 * Example:
 *   VDP_FILL_ATTR_BLINK(4, 1*80+3);
 *--------------------------------------------------------------------------*/
#define VDP_FILL_ATTR_BLINK(len, pos)                                                              \
  do                                                                                               \
  {                                                                                                \
    vdp_fill_attribute((len), ((uint16_t) (pos) | 0x8000));                                        \
  } while (0)

/*----------------------------------------------------------------------------
 * VDP_FILL_ATTR_NORMAL — convenience macro: fill attributes with blink disabled
 *
 * Example:
 *   VDP_FILL_ATTR_NORMAL(4, 1*80+3);
 *--------------------------------------------------------------------------*/
#define VDP_FILL_ATTR_NORMAL(len, pos)                                                             \
  do                                                                                               \
  {                                                                                                \
    vdp_fill_attribute((len), ((uint16_t) (pos) & 0x7FFF));                                        \
  } while (0)

#endif /* __VDP_TEXT80_H */