/*
 * MSX-AUDIO_io.h - Y8950 (MSX-AUDIO) register access with correct timing
 */
 
#ifndef __MSX_AUDIO_IO_H
#define __MSX_AUDIO_IO_H
 
#include <stdint.h>
 
/* Detect timing source and reset delay state. Must be called once from
   msx_audio_present(), before the first register access. Safe to repeat. */
void msx_audio_io_init(void);
 
/* Block until the pending delay after the last register write has elapsed.
   Call this before reading the status port directly right after a register
   write, otherwise the chip may not have updated the status yet (on turbo R
   the data-write delay is paid lazily by the next register access). */
void msx_audio_io_settle(void);
 
/* Write a register, honouring the chip's address and data delays. */
void msx_audio_write_register_internal(const uint8_t reg, const uint8_t value);
 
/* Read a register, honouring pending delays and the address delay. */
uint8_t msx_audio_read_register_internal(const uint8_t reg);
 
#endif /* __MSX_AUDIO_IO_H */
 