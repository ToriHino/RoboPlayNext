/*
 * MSX-MUSIC_setup.c - Setup-only routines for MSX-MUSIC.
 *
 */

#pragma codeseg CODE_PAGE_1

#include "opll.h"

#include "slot-detection.h"

#include "msx_music/MSX-MUSIC.h"
#include "MSX-MUSIC_internal.h"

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
        ld (#_msx_music_call_result), a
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
/* Reset the MSX-MUSIC device.                                        */
/* ------------------------------------------------------------------ */
void msx_music_reset(void)
{
  /* (disable interrupts / stop the player tick before this point) */

  msx_music_write_register_internal(OPLL_REG_RHYTHM_MODE, 0x00);

  /* Key off + sustain off for all 9 channels first */
  for (uint8_t i = 0; i < OPLL_FM_CHANNELS; i++)
    msx_music_write_register_internal(OPLL_REG_KEYON_BLOCK(i), 0x00);

  /* Fast-release custom instrument */
  for (uint8_t i = 0; i < 8; i++)
    msx_music_write_register_internal(OPLL_REG_CUSTOM_MOD_AMVIB + i, 0x00);
  msx_music_write_register_internal(OPLL_REG_CUSTOM_MOD_AMVIB + 1, 0x20);
  msx_music_write_register_internal(OPLL_REG_CUSTOM_MOD_AMVIB + 7, 0x0F);

  for (uint8_t i = 0; i < OPLL_FM_CHANNELS; i++)
  {
    msx_music_write_register_internal(OPLL_REG_FNUM_LOW(i), 0x00);
    msx_music_write_register_internal(OPLL_REG_INST_VOLUME(i), 0x0F);
  }

  /* Second key-off pass, now that every channel uses the fast-release patch */
  for (uint8_t i = 0; i < OPLL_FM_CHANNELS; i++)
    msx_music_write_register_internal(OPLL_REG_KEYON_BLOCK(i), 0x00);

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
