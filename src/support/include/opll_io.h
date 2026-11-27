#ifndef OPLL_IO_H
#define OPLL_IO_H

#include <stdint.h>

/* Call once at init (needs the main-ROM interslot routines, so fine under
   MSX-DOS 2). Detects turbo R and selects the delay strategy. */
void opll_io_init(void);

/* Write one YM2413 register, honouring the chip's access timing. */
void opll_write(uint8_t reg, uint8_t val);

#endif
