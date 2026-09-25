#include "../include/keyboard.h"

void kbd_scan(uint8_t *matrix)
{
  for (uint8_t row = 0; row < KBD_NUM_ROWS; row++) {
      matrix[row] = kbd_read_row(row);
  }
}
