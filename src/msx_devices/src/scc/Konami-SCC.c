/**
 * Konami-SCC.c - Implementation file for Konami SCC support.
 *
 * Konami's Sound Custom Chip is a sound extension used in some Konami MSX cartridges featuring a K051649 (SCC) sound chip.
 */

#include "msx_devices_availability.h"

#include "scc/Konami-SCC.h"

#define SCC_NR_OF_CHANNELS  5
#define SCC_WAVEFORM_SIZE   32

#define SCC_PAGE            0x80

#define SELECT_SCC_SLOT     select_scc_slot();
#define DESELECT_SCC_SLOT   deselect_scc_slot();

#define RAMAD2 0xF343

typedef struct
{
    uint8_t  *waveform[SCC_NR_OF_CHANNELS - 1];    /* Channel 4 and 5 are shared */
    uint16_t *frequency[SCC_NR_OF_CHANNELS];
    uint8_t  *volume[SCC_NR_OF_CHANNELS];
    uint8_t  *voice_on;
} SCC_REGISTERS;

static const SCC_REGISTERS g_scc_registers =
{
    { 0x9800, 0x9820, 0x9840, 0x9860 },
    { 0x9880, 0x9882, 0x9884, 0x9886, 0x9888 },
    { 0x988A, 0x988B, 0x988C, 0x988D, 0x988E },
      0x988F
};

/* ------------------------------------------------------------------ */
/* Global state                                                       */
/* ------------------------------------------------------------------ */
static uint8_t  g_scc_slot;
static uint8_t  g_original_slot;

static uint8_t  g_waveform_buffer[SCC_WAVEFORM_SIZE];
static uint8_t *g_waveform_from;
static uint8_t *g_waveform_to;

void select_scc_slot(void) __naked
{
  __asm
    push  af
    push  hl 
    push  de
    push  bc
    ld h, #SCC_PAGE
    ld a, (#_g_scc_slot)
    call  ENASLT
    pop   bc
    pop   de
    pop   hl
    pop   af
    ret
  __endasm;
}

void deselect_scc_slot(void) __naked
{
  __asm
    push  af
    push  hl 
    push  de
    push  bc
    ld h, #SCC_PAGE
    ld a, (#_g_original_slot)
    call  ENASLT
    pop   bc
    pop   de
    pop   hl
    pop   af
    ret
  __endasm;
}

/* ------------------------------------------------------------------ */
/* Set the slot of the SCC device.                                    */
/* ------------------------------------------------------------------ */
void scc_set_slot(const uint8_t slot)
{
  g_scc_slot = slot;

  // Also cache the original RAM slot
  uint8_t* ramad2 = (uint8_t *)RAMAD2;
  g_original_slot = *ramad2;
}

/* ------------------------------------------------------------------ */
/* Write to an SCC register.                                          */
/* ------------------------------------------------------------------ */
void scc_write_register(const uint8_t reg, const uint8_t value)
{
  SELECT_SCC_SLOT
  uint8_t* address = (uint8_t *)(SCC_REGISTER_BASE + reg);
  *address = value;
  DESELECT_SCC_SLOT
}

/* ------------------------------------------------------------------ */
/* Set the waveform for a specific SCC channel.                       */
/* ------------------------------------------------------------------ */
void scc_set_waveform(const uint8_t channel, const uint8_t* waveform)
{
  if (channel >= SCC_NR_OF_CHANNELS || waveform == 0)
  {
    return;
  }

  uint8_t waveform_channel = channel;
  if (waveform_channel >= (SCC_NR_OF_CHANNELS - 1))
  {
    waveform_channel = SCC_NR_OF_CHANNELS - 2;
  }

  g_waveform_from = (uint8_t*)waveform;
  g_waveform_to   = (void *)g_scc_registers.waveform[waveform_channel];

  __asm
    ld hl, (_g_waveform_from)
    ld de, #_g_waveform_buffer
    ld bc, #32
    ldir
  __endasm;

  SELECT_SCC_SLOT

  __asm
    ld hl, #_g_waveform_buffer
    ld de, (_g_waveform_to)
    ld bc, #32
    ldir
  __endasm;

  DESELECT_SCC_SLOT
}

/* ------------------------------------------------------------------ */
/* Set the frequency for a specific SCC channel.                      */
/* ------------------------------------------------------------------ */
void scc_set_frequency(const uint8_t channel, const uint16_t frequency)
{
  if (channel >= SCC_NR_OF_CHANNELS)
  {
    return;
  }

  SELECT_SCC_SLOT
  *g_scc_registers.frequency[channel] = frequency;
  DESELECT_SCC_SLOT
}

/* ------------------------------------------------------------------ */
/* Set the volume for a specific SCC channel.                         */
/* ------------------------------------------------------------------ */
void scc_set_volume(const uint8_t channel, const uint8_t volume)
{
  if (channel >= SCC_NR_OF_CHANNELS)
  {
    return;
  }
 
  SELECT_SCC_SLOT
  *g_scc_registers.volume[channel] = volume;
  DESELECT_SCC_SLOT
}