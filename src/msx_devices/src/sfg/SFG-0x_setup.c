/*
 * SFG-0x_setup.c - Detection and reset routines for the SFG-0x device.
 *
 */

#pragma codeseg CODE_PAGE_1

#include "slot-detection.h"
#include "opm.h"
#include "sfg/SFG-0x.h"
#include "SFG-0x_internal.h"

#define OPM_ID_ADDRESS 0x0080

#define SFG_TIMER_PROBE_TIMEOUT 0xFFFF

static const char g_sfg_id[] = "MCHFM0";

static uint8_t g_sfg_call_result;
static uint8_t g_sfg_index;

static bool test_slot(uint8_t slot)
{
  bool result = true;
  g_sfg_slot  = slot;

  for (uint8_t i = 0; i < (sizeof(g_sfg_id) - 1); i++)
  {
    g_sfg_index = i;

    // clang-format off
    __asm
      push bc
      push de
      ld   hl, #OPM_ID_ADDRESS
      ld   a,(_g_sfg_index)
      add  a, l
      ld   l, a
      jr   nc, 0$
      inc  h
0$:
      ld   a,(_g_sfg_slot)
      call RDSLT
      ld   hl, #_g_sfg_call_result
      ld   (hl), a
      pop  de
      pop  bc
    __endasm;
    // clang-format on

    if (g_sfg_call_result != g_sfg_id[i])
    {
      result = false;
      break;
    }
  }

  return result;
}

bool sfg_present(void)
{
  bool present = find_device_in_slots(test_slot);

  // Detect the used chip type (OPM vs OPP)
  if (present)
  {
    g_sfg_chip = sfg_detect_chip();
  }

  return present;
}

void sfg_reset(void)
{
  uint8_t ch, slot;

  /* Key off first so later envelope and level writes cannot retrigger voices. */
  for (ch = 0; ch < OPM_FM_CHANNELS; ch++)
    sfg_write_register_internal(OPM_REG_KEY_ON, ch);

  /* Disable routing and silence every operator before clearing its state. */
  for (ch = 0; ch < OPM_FM_CHANNELS; ch++)
    sfg_write_register_internal(OPM_REG_FEEDBACK_CONNECTION + ch, 0x00);

  for (slot = 0; slot < OPM_OPERATOR_SLOTS; slot++)
    sfg_write_register_internal(OPM_REG_TOTAL_LEVEL + slot, OPM_TOTAL_LEVEL_MAX);

  sfg_write_register_internal(OPM_REG_TEST, OPM_TEST_LFO_PHASE_RESET);
  sfg_write_register_internal(OPM_REG_TEST, 0x00);

  sfg_write_register_internal(OPM_REG_LFO_FREQUENCY, 0x00);
  sfg_write_register_internal(OPM_REG_PMD_AMD, OPM_PMD_AMD_AMD_RESET);
  sfg_write_register_internal(OPM_REG_PMD_AMD, OPM_PMD_AMD_PMD_RESET);
  sfg_write_register_internal(OPM_REG_CONTROL_LFO_WAVEFORM, 0x00);

  sfg_write_register_internal(OPM_REG_NOISE, 0x00);

  /* Clear per-operator envelope and pitch state for deterministic reset. */
  for (slot = 0; slot < OPM_OPERATOR_SLOTS; slot++)
  {
    sfg_write_register_internal(OPM_REG_DETUNE_MULTIPLE + slot, 0x00);
    sfg_write_register_internal(OPM_REG_KEY_SCALE_ATTACK_RATE + slot, 0x00);
    sfg_write_register_internal(OPM_REG_AMS_DECAY1_RATE + slot, 0x00);
    sfg_write_register_internal(OPM_REG_DETUNE2_DECAY2_RATE + slot, 0x00);
    sfg_write_register_internal(OPM_REG_DECAY1_LEVEL_RELEASE_RATE + slot, 0x00);
  }
}

/* ------------------------------------------------------------------ */
/* Detect the FM chip installed in the SFG-0x device.                 */
/*                                                                    */
/* Timer A provides a reference for determining the Timer B divider. */
/* OPM Timer B overflows before Timer A, whereas OPP Timer B          */
/* overflows after Timer A.                                           */
/* ------------------------------------------------------------------ */
sfg_chip_t sfg_detect_chip(void)
{
  uint16_t   timeout;
  uint8_t    status;
  sfg_chip_t chip = SFG_CHIP_UNKNOWN;

  /*
   * Stop both timers and clear their overflow flags.
   */
  sfg_write_register_internal(OPM_REG_TIMER, OPM_RESET_A | OPM_RESET_B);

  /*
   * Timer A:
   * Counter = 0x100
   * Period  = (1024 - 256) * 64
   *         = 49152 master clocks.
   */
  sfg_write_register_internal(OPM_REG_CLKA1, 0x40);
  sfg_write_register_internal(OPM_REG_CLKA2, 0x00);

  /*
   * Timer B:
   * Counter = 0xE0
   *
   * OPM period = 32 * 1024 = 32768 clocks.
   * OPP period = 32 * 2048 = 65536 clocks.
   */
  sfg_write_register_internal(OPM_REG_CLKB, 0xE0);

  /*
   * Start both timers simultaneously.
   * Interrupt generation is not enabled.
   */
  sfg_write_register_internal(OPM_REG_TIMER, OPM_LOAD_A | OPM_LOAD_B | OPM_RESET_A | OPM_RESET_B |
                                                 OPM_IRQEN_A | OPM_IRQEN_B);

  /*
   * Wait for Timer A overflow.
   */
  timeout = SFG_TIMER_PROBE_TIMEOUT;

  while (timeout != 0)
  {
    status = sfg_read_status_register();

    if (status & OPM_STATUS_TIMER_A)
    {
      chip = (status & OPM_STATUS_TIMER_B) ? SFG_CHIP_OPM : SFG_CHIP_OPP;
      break;
    }

    timeout--;
  }

  /*
   * Stop both timers and clear their overflow flags.
   */
  sfg_write_register_internal(OPM_REG_TIMER, OPM_RESET_A | OPM_RESET_B);

  return chip;
}
