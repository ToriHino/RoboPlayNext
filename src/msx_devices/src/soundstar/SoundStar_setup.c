/*
 * SoundStar_setup.c - Setup-only routines for SoundStar.
 *
 */

#pragma codeseg CODE_PAGE_1

#include "slot-detection.h"

#include "saa1099.h"
#include "soundstar/SoundStar.h"
#include "SoundStar_internal.h"

#define SOUNDSTAR_ID_ADDRESS 0x4010

/* ------------------------------------------------------------------ */
/* Identifier ID for the SoundStar device.                            */
/* ------------------------------------------------------------------ */
static const char soundstar_device_id[] = "SAA1099";

/* ------------------------------------------------------------------ */
/* Global state                                                       */
/* ------------------------------------------------------------------ */
static uint8_t g_soundstar_slot;
static uint8_t g_soundstar_call_result;
static uint8_t g_soundstar_index;

/* ------------------------------------------------------------------ */
/* Test a slot for a SoundStar device.                                */
/* ------------------------------------------------------------------ */
static bool test_slot(uint8_t slot)
{
  bool result      = true;
  g_soundstar_slot = slot;

  for (uint8_t i = 0; i < (sizeof(soundstar_device_id) - 1); i++)
  {
    g_soundstar_index = i;

    // clang-format off
    __asm
      push bc
      push de
      ld   hl, #SOUNDSTAR_ID_ADDRESS
      ld   a,(_g_soundstar_index)
      add  a, l
      ld   l, a
      jr   nc, 0$
      inc  h
    0$:
      ld   a,(_g_soundstar_slot)
      call RDSLT
      ld   hl, #_g_soundstar_call_result
      ld   (hl), a
      pop  de
      pop  bc
    __endasm;
    // clang-format on

    if (g_soundstar_call_result != soundstar_device_id[i])
    {
      result = false;
      break;
    }
  }

  return result;
}

/* ------------------------------------------------------------------ */
/* Probe for a SoundStar device.                                      */
/* ------------------------------------------------------------------ */
bool soundstar_present(void)
{
  return find_device_in_slots(test_slot);
}

/* ------------------------------------------------------------------ */
/* Reset the SoundStar device.                                        */
/* ------------------------------------------------------------------ */
void soundstar_reset(void)
{
  soundstar_write_register_internal(SAA1099_RESET_SOUND_ENABLE, 0x02);

  for (uint8_t i = 0; i < 0x20; i++)
  {
    soundstar_write_register_internal(i, 0x00);
  }

  soundstar_write_register_internal(SAA1099_RESET_SOUND_ENABLE, 0x01);
}
