/*
 * MSX-MUSIC_io.h - YM2413 (OPLL / MSX-MUSIC) register access with correct timing
 */
 
#ifndef __MSX_MUSIC_IO_H
#define __MSX_MUSIC_IO_H
 
#include <stdint.h>
 
/* Detect timing source and reset delay state. Must be called once from
   msx_music_present(), before the first register write. Safe to repeat. */
void msx_music_io_init(void);
 
/* Write an OPLL register, honouring the chip's index and data delays.
   The OPLL has no readable registers, so no read or settle function exists. */
void msx_music_write_register_internal(const uint8_t reg, const uint8_t value);
 
#endif /* __MSX_MUSIC_IO_H */
 