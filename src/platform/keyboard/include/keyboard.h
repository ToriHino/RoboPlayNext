#ifndef __KEYBOARD_H
#define __KEYBOARD_H

/*
 * MSX keyboard matrix access via direct PPI I/O (ports #AA / #A9).
 *
 * By RoboSoft (c) 2026.  Released under the MIT License.
 *
 * IMPORTANT — layout portability:
 * Only rows 6-10 have a fixed meaning across (almost) every MSX model:
 * SHIFT/CTRL/GRAPH/CAPS/CODE, F1-F5, ESC/TAB/STOP/BS/SELECT/RETURN,
 * SPACE/HOME/INS/DEL/arrow keys, and the numeric keypad. Rows 0-5 (letters,
 * digits, punctuation) differ between International (QWERTY), Japanese,
 * Spanish/Argentinian, Russian and UK keyboards — see
 * https://map.grauw.nl/articles/keymatrix.php for the full set of tables.
 * The MSXKEY_INTL_* constants below are the International layout only.
 * If you need actual character identity (not physical position) across
 * regions, read the keyboard-version nibble at BIOS address 0x002C, or
 * source the mapping from BIOS NEWKEY (see note at the bottom of this file).
 *
 * Also note "key ghosting": pressing 3+ keys at once can make the matrix
 * report a key that wasn't physically pressed. Harmless for single
 * hotkeys, but don't build combo-heavy chords on this without accounting
 * for it.
 */

/* number of matrix rows scanned (0-10). Row 11 exists only on a few
 * Panasonic turboR models for extra keys and is not read here. */

#include <stdint.h>

 #define KBD_NUM_ROWS 11

/* Build a (row,col) key code as a single byte: bits 3-6 = row, bits 0-2 = col */
#define MSXKEY(row, col) ((uint8_t)(((row) << 3) | (col)))

/* --- rows 6-10: same on (virtually) every MSX --- */
#define MSXKEY_SHIFT        MSXKEY(6, 0)
#define MSXKEY_CTRL         MSXKEY(6, 1)
#define MSXKEY_GRAPH        MSXKEY(6, 2)
#define MSXKEY_CAPS         MSXKEY(6, 3)
#define MSXKEY_CODE         MSXKEY(6, 4)
#define MSXKEY_F1           MSXKEY(6, 5)
#define MSXKEY_F2           MSXKEY(6, 6)
#define MSXKEY_F3           MSXKEY(6, 7)

#define MSXKEY_F4           MSXKEY(7, 0)
#define MSXKEY_F5           MSXKEY(7, 1)
#define MSXKEY_ESC          MSXKEY(7, 2)
#define MSXKEY_TAB          MSXKEY(7, 3)
#define MSXKEY_STOP         MSXKEY(7, 4)
#define MSXKEY_BS           MSXKEY(7, 5)
#define MSXKEY_SELECT       MSXKEY(7, 6)
#define MSXKEY_RETURN       MSXKEY(7, 7)

#define MSXKEY_SPACE        MSXKEY(8, 0)
#define MSXKEY_HOME         MSXKEY(8, 1)
#define MSXKEY_INS          MSXKEY(8, 2)
#define MSXKEY_DEL          MSXKEY(8, 3)
#define MSXKEY_LEFT         MSXKEY(8, 4)
#define MSXKEY_UP           MSXKEY(8, 5)
#define MSXKEY_DOWN         MSXKEY(8, 6)
#define MSXKEY_RIGHT        MSXKEY(8, 7)

#define MSXKEY_NUM_MUL      MSXKEY(9, 0)
#define MSXKEY_NUM_PLUS     MSXKEY(9, 1)
#define MSXKEY_NUM_DIV      MSXKEY(9, 2)
#define MSXKEY_NUM0         MSXKEY(9, 3)
#define MSXKEY_NUM1         MSXKEY(9, 4)
#define MSXKEY_NUM2         MSXKEY(9, 5)
#define MSXKEY_NUM3         MSXKEY(9, 6)
#define MSXKEY_NUM4         MSXKEY(9, 7)

#define MSXKEY_NUM5         MSXKEY(10, 0)
#define MSXKEY_NUM6         MSXKEY(10, 1)
#define MSXKEY_NUM7         MSXKEY(10, 2)
#define MSXKEY_NUM8         MSXKEY(10, 3)
#define MSXKEY_NUM9         MSXKEY(10, 4)
#define MSXKEY_NUM_MINUS    MSXKEY(10, 5)
#define MSXKEY_NUM_COMMA    MSXKEY(10, 6)
#define MSXKEY_NUM_DOT      MSXKEY(10, 7)

/* --- rows 0-5: INTERNATIONAL (QWERTY) layout only --- */
#define MSXKEY_INTL_0           MSXKEY(0, 0)
#define MSXKEY_INTL_1           MSXKEY(0, 1)
#define MSXKEY_INTL_2           MSXKEY(0, 2)
#define MSXKEY_INTL_3           MSXKEY(0, 3)
#define MSXKEY_INTL_4           MSXKEY(0, 4)
#define MSXKEY_INTL_5           MSXKEY(0, 5)
#define MSXKEY_INTL_6           MSXKEY(0, 6)
#define MSXKEY_INTL_7           MSXKEY(0, 7)

#define MSXKEY_INTL_8           MSXKEY(1, 0)
#define MSXKEY_INTL_9           MSXKEY(1, 1)
#define MSXKEY_INTL_MINUS       MSXKEY(1, 2)
#define MSXKEY_INTL_EQUALS      MSXKEY(1, 3)
#define MSXKEY_INTL_BACKSLASH   MSXKEY(1, 4)
#define MSXKEY_INTL_LBRACKET    MSXKEY(1, 5)
#define MSXKEY_INTL_RBRACKET    MSXKEY(1, 6)
#define MSXKEY_INTL_SEMICOLON   MSXKEY(1, 7)

#define MSXKEY_INTL_QUOTE       MSXKEY(2, 0)
#define MSXKEY_INTL_BACKTICK    MSXKEY(2, 1)
#define MSXKEY_INTL_COMMA       MSXKEY(2, 2)
#define MSXKEY_INTL_PERIOD      MSXKEY(2, 3)
#define MSXKEY_INTL_SLASH       MSXKEY(2, 4)
#define MSXKEY_INTL_DEAD        MSXKEY(2, 5)  /* accent dead key */
#define MSXKEY_INTL_A           MSXKEY(2, 6)
#define MSXKEY_INTL_B           MSXKEY(2, 7)

#define MSXKEY_INTL_C           MSXKEY(3, 0)
#define MSXKEY_INTL_D           MSXKEY(3, 1)
#define MSXKEY_INTL_E           MSXKEY(3, 2)
#define MSXKEY_INTL_F           MSXKEY(3, 3)
#define MSXKEY_INTL_G           MSXKEY(3, 4)
#define MSXKEY_INTL_H           MSXKEY(3, 5)
#define MSXKEY_INTL_I           MSXKEY(3, 6)
#define MSXKEY_INTL_J           MSXKEY(3, 7)

#define MSXKEY_INTL_K           MSXKEY(4, 0)
#define MSXKEY_INTL_L           MSXKEY(4, 1)
#define MSXKEY_INTL_M           MSXKEY(4, 2)
#define MSXKEY_INTL_N           MSXKEY(4, 3)
#define MSXKEY_INTL_O           MSXKEY(4, 4)
#define MSXKEY_INTL_P           MSXKEY(4, 5)
#define MSXKEY_INTL_Q           MSXKEY(4, 6)
#define MSXKEY_INTL_R           MSXKEY(4, 7)

#define MSXKEY_INTL_S           MSXKEY(5, 0)
#define MSXKEY_INTL_T           MSXKEY(5, 1)
#define MSXKEY_INTL_U           MSXKEY(5, 2)
#define MSXKEY_INTL_V           MSXKEY(5, 3)
#define MSXKEY_INTL_W           MSXKEY(5, 4)
#define MSXKEY_INTL_X           MSXKEY(5, 5)
#define MSXKEY_INTL_Y           MSXKEY(5, 6)
#define MSXKEY_INTL_Z           MSXKEY(5, 7)

/*
 * Read one matrix row (0-10) directly from the PPI.
 * Bit N of the result corresponds to column N; bit == 0 means that key
 * is currently pressed, bit == 1 means it is not. Implemented in
 * keyboard.s using the __sdcccall(1) register convention.
 */
extern uint8_t kbd_read_row(uint8_t row) __sdcccall(1);

/*
 * Scan all KBD_NUM_ROWS rows into caller-supplied buffer (must have room
 * for KBD_NUM_ROWS bytes). Buffer is in raw PPI form (bit=0 -> pressed).
 */
void kbd_scan(uint8_t *matrix);

/* Test whether a MSXKEY_* code is down in a buffer filled by kbd_scan(). */
#define KBD_DOWN(matrix, keycode) \
    ((((matrix)[(keycode) >> 3] >> ((keycode) & 7)) & 1) == 0)


#endif /* __KEYBOARD_H */
