/*
 * Konami-SCC_setup.c - Setup-only routines for Konami SCC.
 *
 */

#pragma codeseg CODE_PAGE_1

#include "slot-detection.h"

#include "scc/Konami-SCC.h"
#include "Konami-SCC_internal.h"

static volatile uint8_t  g_io_slot;
static volatile uint16_t g_io_address;
static volatile uint8_t  g_io_data;

/* ------------------------------------------------------------------ */
/* Read a register of the Konami SCC device.                          */
/* ------------------------------------------------------------------ */
static uint8_t scc_read(uint8_t slot, uint16_t address)
{
  g_io_slot    = slot;
  g_io_address = address;

  // clang-format off
  __asm
    ld a, (#_g_io_slot)
    ld hl, (#_g_io_address)
    call RDSLT
    ld (#_g_io_data), a
  __endasm;
  // clang-format on

  return g_io_data;
}

/* ------------------------------------------------------------------ */
/* Write to a register of the Konami SCC device.                      */
/* ------------------------------------------------------------------ */
static void scc_write(uint8_t slot, uint16_t address, uint8_t value)
{
  g_io_slot    = slot;
  g_io_address = address;
  g_io_data    = value;

  // clang-format off
  __asm
    ld a, (#_g_io_data)
    ld e, a
    ld a, (#_g_io_slot)
    ld hl, (#_g_io_address)
    call WRSLT
  __endasm;
  // clang-format on
}

/* ------------------------------------------------------------------ */
/* Test a slot for a Konami SCC device.                               */
/* ------------------------------------------------------------------ */
static bool test_slot(uint8_t slot)
{
  bool result;

  g_scc_slot = slot;

  static uint8_t original_bank_select;
  static uint8_t original_register_base;

  original_bank_select   = scc_read(slot, SCC_BANK_SELECT);
  original_register_base = scc_read(slot, SCC_REGISTER_BASE);

  scc_write(slot, SCC_BANK_SELECT, 0x3f);

  scc_write(slot, SCC_REGISTER_BASE, 0x00);
  result = (scc_read(slot, SCC_REGISTER_BASE) == 0x00);

  scc_write(slot, SCC_REGISTER_BASE, 0xff);
  result = result && (scc_read(slot, SCC_REGISTER_BASE) == 0xff);

  result = result && (scc_read(slot, SCC_BANK_SELECT) != 0x3f);

  scc_write(slot, SCC_BANK_SELECT, original_bank_select);
  scc_write(slot, SCC_REGISTER_BASE, original_register_base);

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
/* Reset the Konami SCC device.                                       */
/* ------------------------------------------------------------------ */
void scc_reset(void)
{
  scc_write(g_scc_slot, (uint16_t) SCC_BANK_SELECT, 0x3f);

  for (uint8_t i = 0; i < SCC_NR_OF_CHANNELS - 1; i++)
  {
    for (uint8_t j = 0; j < SCC_WAVEFORM_SIZE; j++)
    {
      scc_write(g_scc_slot, (uint16_t) (g_scc_registers.waveform[i] + j), 0);
    }
  }

  for (uint8_t i = 0; i < SCC_NR_OF_CHANNELS; i++)
  {
    uint16_t freq_addr = (uint16_t) g_scc_registers.frequency[i];

    scc_write(g_scc_slot, freq_addr, 0);     /* frequency low byte  */
    scc_write(g_scc_slot, freq_addr + 1, 0); /* frequency high byte */
    scc_write(g_scc_slot, (uint16_t) g_scc_registers.volume[i], 0);
  }

  scc_write(g_scc_slot, (uint16_t) g_scc_registers.voice_on, 0x1F);
}