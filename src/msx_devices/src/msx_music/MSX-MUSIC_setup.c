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
static void msx_music_keyoff_all(void)
{
  for (uint8_t i = 0; i < OPLL_FM_CHANNELS; i++)
    msx_music_write_register_internal(OPLL_REG_KEYON_BLOCK(i), 0x00);
}

void msx_music_reset(void)
{
  __asm
    ld      a,i
    jp      pe,1$           ; IFF2 was 1
    ld      a,i             ; read again to rule out the bug
1$: push    af
    di
  __endasm;

  /* Rhythm off */
  msx_music_write_register_internal(OPLL_REG_RHYTHM_MODE, 0x00);

  /* 1. Fast-release custom instrument, BOTH operators sustained-type with RR=15 */
  for (uint8_t i = 0; i < 8; i++)
    msx_music_write_register_internal(OPLL_REG_CUSTOM_MOD_AMVIB + i, 0x00);
  msx_music_write_register_internal(OPLL_REG_CUSTOM_MOD_AMVIB + 0, 0x20); /* mod EG type */
  msx_music_write_register_internal(OPLL_REG_CUSTOM_MOD_AMVIB + 1, 0x20); /* car EG type */
  msx_music_write_register_internal(OPLL_REG_CUSTOM_MOD_AMVIB + 2, 0x3F); /* mod TL max  */
  msx_music_write_register_internal(OPLL_REG_CUSTOM_MOD_AMVIB + 6, 0x0F); /* mod RR=15   */
  msx_music_write_register_internal(OPLL_REG_CUSTOM_MOD_AMVIB + 7, 0x0F); /* car RR=15   */

  /* 2. Select that instrument on every channel, lowest volume */
  for (uint8_t i = 0; i < OPLL_FM_CHANNELS; i++)
    msx_music_write_register_internal(OPLL_REG_INST_VOLUME(i), 0x0F);

  /* 3. NOW key off (releases at RR=15), clear F-number */
  msx_music_keyoff_all();
  for (uint8_t i = 0; i < OPLL_FM_CHANNELS; i++)
    msx_music_write_register_internal(OPLL_REG_FNUM_LOW(i), 0x00);
  msx_music_keyoff_all();   /* cheap insurance against a dropped write */

  /* 4. Toggle once more the volume on all channels */
  for (uint8_t i = 0; i < OPLL_FM_CHANNELS; i++)
    msx_music_write_register_internal(OPLL_REG_INST_VOLUME(i), 0x00);

  for (uint8_t i = 0; i < OPLL_FM_CHANNELS; i++)
    msx_music_write_register_internal(OPLL_REG_INST_VOLUME(i), 0x0F);


  if (g_msx_music_external)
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

  __asm
    pop     af              ; P/V = old IFF2
    jp      po,2$           ; PO (P/V=0) -> interrupts were disabled
    ei
2$:
  __endasm;

}