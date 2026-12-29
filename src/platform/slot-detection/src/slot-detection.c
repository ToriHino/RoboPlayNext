/*
 * Generic device finder routine
 */

#pragma codeseg CODE_PAGE_1

#include "../include/slot-detection.h"

#define NR_OF_SLOTS    4
#define NR_OF_SUBSLOTS 4

// Address of the MSX BIOS slot (EXPTBL)
#define EXPTBL 0xFCC1

// Execute test_func in all primary and expanded slots
bool find_device_in_slots(slot_test_func_t test_func)
{
  uint8_t *exptbl = (uint8_t *) EXPTBL;
  for (uint8_t i = 0; i < NR_OF_SLOTS; i++)
  {
    if (!(exptbl[i] & 0x80))
    {
      // Primary slot
      if (test_func(i)) return true;
    }
    else
    {
      // Expanded slot - test all subslots
      for (uint8_t sub = 0; sub < NR_OF_SUBSLOTS; sub++)
      {
        uint8_t sub_slot = 0x80 | (sub << 2) | i;
        if (test_func(sub_slot)) return true;
      }
    }
  }

  return false;
}