/*
 * MoonSound_adpcm_load.c - ADPCM load-time code for MoonSound.
 *
 * Everything here is only needed while a player loads its samples: decoding
 * ADPCM into OPL4 wave RAM and writing the RAM headers. It is kept out of
 * page 0 and built into CODE_PAGE_1. Nothing in the resident driver calls into
 * this file; the host calls it through wrappers that map the page first.
 * State lives in MoonSound.c (see MoonSound_adpcm_internal.h).
 */

#pragma codeseg CODE_PAGE_1

#include "msx_devices_availability.h"

#include "moonsound/MoonSound.h"
#include "MoonSound_internal.h"
#include "MoonSound_adpcm_internal.h"

#ifndef OPL4_WAIT
#define OPL4_WAIT                                                                                  \
  while (moonsound_status_reg & OPL_STATUS_BUSY_BIT)                                               \
    ;
#endif

/* ------------------------------------------------------------------ */
/* ADPCM -> 8-bit PCM (YM2608 ADPCM-B / Y8950 algorithm).             */
/* Kept to 16-bit shift/add arithmetic, 32-bit maths is too slow on   */
/* a Z80 for a whole sample kit.                                      */
/* ------------------------------------------------------------------ */
static uint8_t moonsound_adpcm_decode_nibble(const uint8_t nibble)
{
  const uint8_t  n  = nibble & 0x07;
  uint16_t       s  = g_adpcm_step;
  uint16_t       d  = s >> 1;
  uint16_t       yn = g_adpcm_yn;
  const uint16_t q  = s >> 6;
  const uint16_t r  = s & 63;

  /* diff = (2n + 1) * step / 8, truncated only once (as the Y8950 does) */
  if (n & 1) d += s;
  d >>= 1;
  if (n & 2) d += s;
  d >>= 1;
  if (n & 4) d += s;

  if (nibble & 0x08)
  {
    yn = (d > yn) ? 0 : (uint16_t) (yn - d);
  }
  else
  {
    yn += d;
    if (yn < d) yn = 0xFFFF;
  }
  g_adpcm_yn = yn;

  /* step = step * {57,57,57,57,77,102,128,153} / 64, exact, with
   * step = 64 * q + r to stay within 16 bits */
  switch (n)
  {
  case 4: /* 77 = 64 + 13 */
    s += (uint16_t) ((q << 3) + (q << 2) + q) + (uint16_t) (((r << 3) + (r << 2) + r) >> 6);
    break;
  case 5: /* 102 = 64 + 38 */
    s += (uint16_t) ((q << 5) + (q << 2) + (q << 1)) +
         (uint16_t) (((r << 5) + (r << 2) + (r << 1)) >> 6);
    break;
  case 6: /* 128 */
    s <<= 1;
    break;
  case 7: /* 153 = 128 + 25 */
    s = (uint16_t) (s << 1) + (uint16_t) ((q << 4) + (q << 3) + q) +
        (uint16_t) (((r << 4) + (r << 3) + r) >> 6);
    break;
  default: /* 57 = 64 - 7, rounding the subtracted part up */
    s -= (uint16_t) ((q << 3) - q) + (uint16_t) (((r << 3) - r + 63) >> 6);
    break;
  }
  if (s < 127)
    s = 127;
  else if (s > 24576)
    s = 24576;
  g_adpcm_step = s;

  /* offset binary -> signed 8-bit */
  return (uint8_t) ((yn >> 8) ^ 0x80);
}

/* ------------------------------------------------------------------ */
/* Wave memory access helpers. Interrupts must be off while in use,   */
/* the timer interrupt would change the selected wave register.       */
/* ------------------------------------------------------------------ */
static void moonsound_wave_memory_begin(const uint32_t address)
{
  moonsound_write_wave_register_internal(OPL_WAVE_DEVICE, MOONSOUND_WAVE_MEMORY_ACCESS);
  moonsound_write_wave_register_internal(OPL_WAVE_MEMORY_ADDRESS_HIGH,
                                         (uint8_t) ((address >> 16) & 0x3F));
  moonsound_write_wave_register_internal(OPL_WAVE_MEMORY_ADDRESS_MID,
                                         (uint8_t) ((address >> 8) & 0xFF));
  moonsound_write_wave_register_internal(OPL_WAVE_MEMORY_ADDRESS_LOW, (uint8_t) (address & 0xFF));

  moonsound_wave_reg = OPL_WAVE_MEMORY_DATA;
  OPL4_WAIT;
}

static void moonsound_wave_memory_end(void)
{
  OPL4_WAIT;
  moonsound_write_wave_register_internal(OPL_WAVE_DEVICE, MOONSOUND_WAVE_SOUND_GENERATION);
}

/* ------------------------------------------------------------------ */
/* Decode 'size' ADPCM bytes and store them at the current write      */
/* position in wave RAM (high nibble first).                          */
/* ------------------------------------------------------------------ */
void moonsound_write_adpcm_data(const uint8_t *const data, const uint16_t size)
{
  uint8_t  pcm[2 * MOONSOUND_ADPCM_CHUNK];
  uint16_t done = 0;

  if (!g_msx_devices_availability.moonsound_available)
  {
    return;
  }

  while (done < size)
  {
    uint16_t       count   = size - done;
    const uint32_t address = MOONSOUND_ADPCM_DATA_BASE + g_adpcm_write_pos;
    uint8_t        i;

    if (count > MOONSOUND_ADPCM_CHUNK) count = MOONSOUND_ADPCM_CHUNK;

    /* Out of wave RAM: drop the rest */
    if (address >= MOONSOUND_ADPCM_RAM_END) break;
    if (address + 2UL * count > MOONSOUND_ADPCM_RAM_END)
    {
      count = (uint16_t) ((MOONSOUND_ADPCM_RAM_END - address) >> 1);
      if (count == 0) break;
    }

    for (i = 0; i < count; i++)
    {
      const uint8_t b = data[done + i];
      pcm[2 * i]      = moonsound_adpcm_decode_nibble(b >> 4);
      pcm[2 * i + 1]  = moonsound_adpcm_decode_nibble(b & 0x0F);
    }

    __asm__("di");
    moonsound_wave_memory_begin(address);
    for (i = 0; i < 2 * count; i++)
    {
      moonsound_wave_data = pcm[i];
    }
    moonsound_wave_memory_end();
    __asm__("ei");

    g_adpcm_write_pos += 2UL * count;
    done += count;
  }
}

/* ------------------------------------------------------------------ */
/* Build the 12-byte RAM header for one sample.                       */
/* Same header layout and envelope as the MBM sample kit loader.      */
/* start_reg / stop_reg are Y8950 register values (units of 8         */
/* samples, stop inclusive).                                          */
/* ------------------------------------------------------------------ */
static void moonsound_adpcm_build_header(uint8_t *const header, const uint16_t start_reg,
                                         const uint16_t stop_reg)
{
  const uint32_t start_pos = (uint32_t) start_reg << 3;
  const uint32_t address   = MOONSOUND_ADPCM_DATA_BASE + start_pos;
  uint32_t       span      = ((uint32_t) stop_reg << 3) + 7;
  uint16_t       length, loop, end;

  /* The OPL4 end field holds 16 bits at most */
  span = (span > start_pos) ? (span - start_pos) : 0;
  if (span > 0xFFFF) span = 0xFFFF;
  length = (uint16_t) span;

  loop = (uint16_t) (length ? length - 1 : 0);
  end  = length ^ 0xFFFF;

  header[0]  = (uint8_t) ((address >> 16) & 0x3F); /* 8-bit PCM + start address */
  header[1]  = (uint8_t) ((address >> 8) & 0xFF);
  header[2]  = (uint8_t) (address & 0xFF);
  header[3]  = (uint8_t) (loop >> 8);
  header[4]  = (uint8_t) (loop & 0xFF);
  header[5]  = (uint8_t) (end >> 8);
  header[6]  = (uint8_t) (end & 0xFF);
  header[7]  = 0;    /* LFO, VIB                  */
  header[8]  = 0xF0; /* AR, D1R                   */
  header[9]  = 0xFF; /* DL, D2R                   */
  header[10] = 0x0F; /* Rate correction, RR       */
  header[11] = 0;    /* AM                        */
}

/* ------------------------------------------------------------------ */
/* Define the sample parts once, before playback starts.              */
/*                                                                    */
/* 'start_stop' holds 'count' pairs of Y8950 register values          */
/* {start, stop, start, stop, ...}, the same values the player later  */
/* writes to ADPCM registers 0x09-0x0C when it triggers a part. All   */
/* headers are written in a single memory access, so triggering a     */
/* part during playback finds its header ready and never has to       */
/* switch the wave section to memory access mode.                     */
/*                                                                    */
/* Only registered parts can be played; a trigger that matches no     */
/* entry is ignored. Parts are non-repeating. Can be called again to  */
/* replace the table. Call after the driver is bound                  */
/* (moonsound_adpcm_reset); the sample data itself may be written     */
/* before or after.                                                   */
/* ------------------------------------------------------------------ */
void moonsound_set_adpcm_sample_table(const uint16_t *const start_stop, const uint8_t count)
{
  uint8_t header[MOONSOUND_ADPCM_HEADER_SIZE];
  uint8_t n = count;
  uint8_t slot, i;

  if (!g_msx_devices_availability.moonsound_available)
  {
    return;
  }

  if (n > MOONSOUND_ADPCM_HEADER_SLOTS) n = MOONSOUND_ADPCM_HEADER_SLOTS;

  g_adpcm_slots_used = n;

  if (n == 0)
  {
    return;
  }

  __asm__("di");
  moonsound_wave_memory_begin(MOONSOUND_ADPCM_RAM_BASE); /* slot 0, address auto-increments */
  for (slot = 0; slot < n; slot++)
  {
    g_adpcm_slot_start[slot] = start_stop[2 * slot];
    g_adpcm_slot_stop[slot]  = start_stop[2 * slot + 1];

    moonsound_adpcm_build_header(header, g_adpcm_slot_start[slot], g_adpcm_slot_stop[slot]);
    for (i = 0; i < MOONSOUND_ADPCM_HEADER_SIZE; i++)
    {
      moonsound_wave_data = header[i];
    }
  }
  moonsound_wave_memory_end();
  __asm__("ei");
}