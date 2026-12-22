/*
 * MSX-MUSIC_setup.c - Setup-only routines for MSX-MUSIC.
 *
 */

#pragma codeseg CODE_PAGE_1

#include "slot-detection.h"

#include "config.h"
#include "msx_music/MSX-MUSIC.h"
#include "MSX-MUSIC_io.h"

#define MSX_MUSIC_ID_ADDRESS_INTERNAL 0x4018
#define MSX_MUSIC_ID_ADDRESS_EXTERNAL 0x401C
#define MSX_MUSIC_SET_IO_ADDRESS      0x7ff6

/* ------------------------------------------------------------------ */
/* Identifier ID's for the MSX-MUSIC device.                          */
/* ------------------------------------------------------------------ */
static const char g_msx_music_internal_id[] = "APRLOPLL";
static const char g_msx_music_external_id[] = "OPLL";

/* ------------------------------------------------------------------ */
/* Global state                                                       */
/* ------------------------------------------------------------------ */
static bool    g_msx_music_external;
static uint8_t g_msx_music_slot;

static uint8_t  msx_music_call_slot;
static uint16_t msx_music_call_address;
static uint8_t  msx_music_call_value;
static uint8_t  msx_music_call_result;

static bool test_slot_id(uint8_t slot, uint16_t address, const char *id, uint8_t length)
{
  g_msx_music_slot    = slot;
  msx_music_call_slot = slot;

  for (uint8_t i = 0; i < length; i++)
  {
    msx_music_call_address = address + i;
    // clang-format off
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
    // clang-format on

    if (msx_music_call_result != id[i]) return false;
  }

  return true;
}

/* ------------------------------------------------------------------ */
/* Test a slot for a MSX-MUSIC device.                                */
/* ------------------------------------------------------------------ */
static bool test_slot(uint8_t slot)
{
  if (test_slot_id(slot, MSX_MUSIC_ID_ADDRESS_INTERNAL, g_msx_music_internal_id,
                   sizeof(g_msx_music_internal_id) - 1))
  {
    g_msx_music_external = false;
    return true;
  }

  if (test_slot_id(slot, MSX_MUSIC_ID_ADDRESS_EXTERNAL, g_msx_music_external_id,
                   sizeof(g_msx_music_external_id) - 1))
  {
    g_msx_music_external = true;
    return true;
  }

  return false;
}

static bool test_external_slot(uint8_t slot)
{
  if (!test_slot_id(slot, MSX_MUSIC_ID_ADDRESS_EXTERNAL, g_msx_music_external_id,
                    sizeof(g_msx_music_external_id) - 1))
    return false;

  g_msx_music_external = true;
  return true;
}

/* ------------------------------------------------------------------ */
/* Probe for a MSX-MUSIC device.                                      */
/* ------------------------------------------------------------------ */
bool msx_music_present(void)
{
  bool found = false;

  if (g_config.prefer_external_opll) found = find_device_in_slots(test_external_slot);

  if (!found) found = find_device_in_slots(test_slot);

  if (found && g_msx_music_external)
  {
    msx_music_call_slot    = g_msx_music_slot;
    msx_music_call_address = MSX_MUSIC_SET_IO_ADDRESS;

    // clang-format off
    __asm
      ld a, (#_msx_music_call_slot)
      ld hl, (#_msx_music_call_address)
      call RDSLT
      ld (#_msx_music_call_result), a
    __endasm;
    // clang-format on

    uint8_t value = msx_music_call_result | 0x01;

    msx_music_call_value = value;
    // clang-format off
    __asm
      ld a, (#_msx_music_call_value)
      ld e, a
      ld d, #0
      ld a, (#_msx_music_call_slot)
      ld hl, (#_msx_music_call_address)
      call WRSLT
    __endasm;
    // clang-format on
  }

  if (found) msx_music_io_init();

  return found;
}

/* ------------------------------------------------------------------ */
/* Reset the MSX-MUSIC device.                                        */
/* ------------------------------------------------------------------ */

void msx_music_reset(void)
{
  // 1. Mute: instrument 15 / volume 15 (max attenuation) on all channels.
  //    0x36-0x38 double as the percussion volumes while rhythm mode is on,
  //    and 0xFF is silent for those too.
  for (uint8_t ch = 0; ch < 9; ch++)
  {
    msx_music_write_register_internal(0x30 + ch, 0xFF);
  }

  // 2. Rhythm mode off + all percussion keys off, test register clear
  msx_music_write_register_internal(0x0E, 0x00);
  msx_music_write_register_internal(0x0F, 0x00);

  // 3. Key-off, block 3, F-Num MSB = 1 on all channels
  for (uint8_t ch = 0; ch < 9; ch++)
  {
    msx_music_write_register_internal(0x20 + ch, 0x07);
  }

  // 4. F-Num LSB = 0x20 on all channels (safe now: muted and keyed off)
  for (uint8_t ch = 0; ch < 9; ch++)
  {
    msx_music_write_register_internal(0x10 + ch, 0x20);
  }
}