/*
 * Konami-SCC_setup.c - Setup-only routines for Konami SCC.
 *
 * This code ends up in page 1 and can be swapped out
 */

#pragma codeseg CODE_PAGE_1

#include "slot-detection.h"

#include "scc/Konami-SCC.h"

#define SCC_NR_OF_CHANNELS 5
#define SCC_WAVEFORM_SIZE 32

typedef struct
{
  uint8_t *waveform[SCC_NR_OF_CHANNELS - 1];
  uint16_t *frequency[SCC_NR_OF_CHANNELS];
  uint8_t *volume[SCC_NR_OF_CHANNELS];
  uint8_t *voice_on;
} SCC_REGISTERS;

/* ------------------------------------------------------------------ */
/* Konami SCC register addresses.                                     */
/* ------------------------------------------------------------------ */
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
static uint8_t g_scc_slot;
static uint8_t g_original_bank_select;
static uint8_t g_original_register_base;

static volatile uint8_t g_io_slot;
static volatile uint16_t g_io_address;
static volatile uint8_t g_io_data;

/* ------------------------------------------------------------------ */
/* Read a register of the Konami SCC device.                          */
/* ------------------------------------------------------------------ */
static uint8_t scc_read(uint8_t slot, uint16_t address)
{
  g_io_slot = slot;
  g_io_address = address;

  __asm
    ld a, (#_g_io_slot)
    ld hl, (#_g_io_address)
    call RDSLT
    ld (#_g_io_data), a
  __endasm;

  return g_io_data;
}

/* ------------------------------------------------------------------ */
/* Write to a register of the Konami SCC device.                      */
/* ------------------------------------------------------------------ */
static void scc_write(uint8_t slot, uint16_t address, uint8_t value)
{
  g_io_slot = slot;
  g_io_address = address;
  g_io_data = value;

  __asm
    ld a, (#_g_io_data)
    ld e, a
    ld a, (#_g_io_slot)
    ld hl, (#_g_io_address)
    call WRSLT
  __endasm;
}

/* ------------------------------------------------------------------ */
/* Test a slot for a Konami SCC device.                               */
/* ------------------------------------------------------------------ */
static bool test_slot(uint8_t slot)
{
  bool result;

  g_scc_slot = slot;

  g_original_bank_select = scc_read(slot, SCC_BANK_SELECT);
  g_original_register_base = scc_read(slot, SCC_REGISTER_BASE);

  scc_write(slot, SCC_BANK_SELECT, 0x3f);

  scc_write(slot, SCC_REGISTER_BASE, 0x00);
  result = (scc_read(slot, SCC_REGISTER_BASE) == 0x00);

  scc_write(slot, SCC_REGISTER_BASE, 0xff);
  result = result && (scc_read(slot, SCC_REGISTER_BASE) == 0xff);

  result = result && (scc_read(slot, SCC_BANK_SELECT) != 0x3f);

  scc_write(slot, SCC_BANK_SELECT, g_original_bank_select);
  scc_write(slot, SCC_REGISTER_BASE, g_original_register_base);

  return result;
}

/* ------------------------------------------------------------------ */
/* Probe for a Konami SCC device.                                      */
/* ------------------------------------------------------------------ */
bool scc_present(void)
{
  return find_device_in_slots(test_slot);
}

/* ------------------------------------------------------------------ */
/* Return a description of the Konami SCC device.                     */
/* ------------------------------------------------------------------ */
char *scc_description(void)
{
  return "Konami SCC";
}

/* ------------------------------------------------------------------ */
/* Return the slot of the detected Konami SCC device.                 */
/* ------------------------------------------------------------------ */
uint8_t scc_get_slot(void)
{
  return g_scc_slot;
}

/* ------------------------------------------------------------------ */
/* Reset the Konami SCC device.                                       */
/* ------------------------------------------------------------------ */
void scc_reset(void)
{
  scc_write(g_scc_slot, SCC_BANK_SELECT, 0x3f);

  for (uint8_t i = 0; i < SCC_NR_OF_CHANNELS - 1; i++)
  {
    for (uint8_t j = 0; j < SCC_WAVEFORM_SIZE; j++)
    {
      scc_write(g_scc_slot, (uint16_t)(g_scc_registers.waveform[i] + j), 0);
    }
  }

  for (uint8_t i = 0; i < SCC_NR_OF_CHANNELS; i++)
  {
    uint16_t freq_addr = (uint16_t)g_scc_registers.frequency[i];

    scc_write(g_scc_slot, freq_addr, 0);       /* frequency low byte  */
    scc_write(g_scc_slot, freq_addr + 1, 0);   /* frequency high byte */
    scc_write(g_scc_slot, (uint16_t)g_scc_registers.volume[i], 0);
  }

  scc_write(g_scc_slot, (uint16_t)g_scc_registers.voice_on, 0x1F);
}