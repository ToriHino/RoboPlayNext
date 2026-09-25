/*
 * MSX-MUSIC_setup.c - Setup-only routines for MSX-MUSIC.
 *
 * This code ends up in page 1 and can be swapped out
 */

#pragma codeseg CODE_PAGE_1

#include "opll.h"

#include "slot-detection.h"

#include "msx_music/MSX-MUSIC.h"

#define MSX_MUSIC_ID_ADDRESS_INTERNAL 0x4018
#define MSX_MUSIC_ID_ADDRESS_EXTERNAL 0x401C
#define MSX_MUSIC_SET_IO_ADDRESS 0x7ff6

/* ------------------------------------------------------------------ */
/* Identifier ID's for the MSX-MUSIC device.                          */
/* ------------------------------------------------------------------ */
static const char g_msx_music_internal_id[] = "APRLOPLL";
static const char g_msx_music_external_id[] = "OPLL";

/* ------------------------------------------------------------------ */
/* Global state                                                       */
/* ------------------------------------------------------------------ */
static bool g_msx_music_external;
static uint8_t g_msx_music_slot;

static uint8_t msx_music_call_slot;
static uint16_t msx_music_call_address;
static uint8_t msx_music_call_value;
static uint8_t msx_music_call_result;

/* ------------------------------------------------------------------ */
/* Test a slot for a MSX-MUSIC device.                                */
/* ------------------------------------------------------------------ */
static bool test_slot(uint8_t slot)
{
  bool result = true;
  g_msx_music_slot = slot;
  msx_music_call_slot = slot;

  for (uint8_t i = 0; i < (sizeof(g_msx_music_internal_id) - 1); i++)
  {
    msx_music_call_address = MSX_MUSIC_ID_ADDRESS_INTERNAL + i;
    __asm
      push bc
      push de
      ld a, (#_msx_music_call_slot)
      ld hl, (#_msx_music_call_address)
      call RDSLT
      ld (#_msx_music_call_result), a
      pop de
      pop bc
    __endasm;

    if (msx_music_call_result != g_msx_music_internal_id[i])
    {
      result = false;
      break;
    }

    g_msx_music_external = false;
  }

  if (!result)
  {
    result = true;
    for (uint8_t i = 0; i < (sizeof(g_msx_music_external_id) - 1); i++)
    {
      msx_music_call_address = MSX_MUSIC_ID_ADDRESS_EXTERNAL + i;
      __asm
        push bc
        push de
        ld a, (#_msx_music_call_slot)
        ld hl, (#_msx_music_call_address)
        call RDSLT
        pop de
        pop bc
      __endasm;

      if (msx_music_call_result != g_msx_music_external_id[i])
      {
        result = false;
        break;
      }

      g_msx_music_external = true;
    }
  }

  return result;
}

/* ------------------------------------------------------------------ */
/* Write to a register of the MSX-MUSIC device.                       */
/* ------------------------------------------------------------------ */
static void msx_music_write_register_local(const uint8_t reg, const uint8_t value)
{
  reg;
  value;

  __asm
    out  (_msx_music_address_port), a
    in   a, (_msx_music_address_port)
    in   a, (_msx_music_address_port)
    ld   a, l
    out  (_msx_music_data_port), a
    in   a, (0x9a)
    in   a, (0x9a)
  __endasm;
}

/* ------------------------------------------------------------------ */
/* Probe for a MSX-MUSIC device.                                      */
/* ------------------------------------------------------------------ */
bool msx_music_present(void)
{
  bool found = find_device_in_slots(test_slot);

  if (found && g_msx_music_external)
  {
    msx_music_call_slot = g_msx_music_slot;
    msx_music_call_address = MSX_MUSIC_SET_IO_ADDRESS;

    __asm
      ld a, (#_msx_music_call_slot)
      ld hl, (#_msx_music_call_address)
      call RDSLT
      ld (#_msx_music_call_result), a
    __endasm;

    uint8_t value = msx_music_call_result | 0x01;

    msx_music_call_value = value;
    __asm
      ld a, (#_msx_music_call_value)
      ld e, a
      ld d, #0
      ld a, (#_msx_music_call_slot)
      ld hl, (#_msx_music_call_address)
      call WRSLT
    __endasm;
  }

  return found;
}

/* ------------------------------------------------------------------ */
/* Returns a description of the MSX-MUSIC device.                     */
/* ------------------------------------------------------------------ */
char *msx_music_description(void)
{
  if (g_msx_music_external)
  {
    return "MSX-MUSIC (External)";
  }

  return "MSX-MUSIC (Internal)";
}

/* ------------------------------------------------------------------ */
/* Reset the MSX-MUSIC device.                                        */
/* ------------------------------------------------------------------ */
void msx_music_reset(void)
{
  msx_music_write_register_local(OPLL_REG_RHYTHM_MODE, 0x00);
  msx_music_write_register_local(OPLL_REG_CUSTOM_CAR_SLRR, 0x0F);

  for(uint8_t i = 0; i < OPLL_FM_CHANNELS; i++)
  {
    msx_music_write_register_local(OPLL_REG_VOLUME(i), 0x0F);
    msx_music_write_register_local(OPLL_REG_FNUM_LOW(i), 0x00);
    msx_music_write_register_local(OPLL_REG_KEYON_BLOCK(i), 0x00);
  }

  for (uint8_t i = OPLL_REG_CUSTOM_MOD_AMVIB; i < OPLL_REG_VOLUME(OPLL_FM_CHANNELS); i++)
  {
    msx_music_write_register_local(i, 0x00);
  }

  if(g_msx_music_external)
  {
    /* Reset direct I/O access */
    msx_music_call_slot = g_msx_music_slot;
    msx_music_call_address = MSX_MUSIC_SET_IO_ADDRESS;

    __asm
      ld a, (#_msx_music_call_slot)
      ld hl, (#_msx_music_call_address)
      call RDSLT
      ld (#_msx_music_call_result), a
    __endasm;

    uint8_t value = msx_music_call_result & 0xFE;

    msx_music_call_value = value;
    __asm
      ld a, (#_msx_music_call_value)
      ld e, a
      ld d, #0
      ld a, (#_msx_music_call_slot)
      ld hl, (#_msx_music_call_address)
      call WRSLT
    __endasm;
  }
}