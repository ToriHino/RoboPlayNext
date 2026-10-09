/*
 * SFG-0x_setup.c - Setup-only routines for SFG-0x.
 */

#include "slot-detection.h"

#include "opm.h"
#include "sfg/SFG-0x.h"

#define OPM_ID_ADDRESS 0x0080

/* ------------------------------------------------------------------ */
/* Identifier ID's for the SFG-0x device.                             */
/* ------------------------------------------------------------------ */
static const char g_sfg_id[] = "MCHFM0";

/* ------------------------------------------------------------------ */
/* Global state                                                       */
/* ------------------------------------------------------------------ */
extern uint8_t g_sfg_slot;

static uint8_t g_sfg_call_result;
static uint8_t g_sfg_index;
static uint8_t g_sfg_register;
static uint8_t g_sfg_value;

/* ------------------------------------------------------------------ */
/* Test a slot for a SFG-0x device.                                   */
/* ------------------------------------------------------------------ */
static bool test_slot(uint8_t slot)
{
  bool result = true;
  g_sfg_slot = slot;

  for (uint8_t i = 0; i < (sizeof(g_sfg_id) - 1); i++)
  {
    g_sfg_index = i;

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

    if (g_sfg_call_result != g_sfg_id[i])
    {
      result = false;
      break;
    }
  }

  return result;
}

/* ------------------------------------------------------------------ */
/* Read the status register of the SFG-0x device.                     */
/* ------------------------------------------------------------------ */
static uint8_t sfg_read_status_register_local(void) __naked
{
  __asm
    ld   hl, #SFG_STATUS_REGISTER
    ld   a, (_g_sfg_slot)
    call RDSLT
    ret
  __endasm;
}

/* ------------------------------------------------------------------ */
/* Write to a register of the SFG-0x device.                          */
/* ------------------------------------------------------------------ */
static void sfg_write_register_local(uint8_t reg, uint8_t value)
{
  g_sfg_register = reg;
  g_sfg_value = value;

  __asm
    ld a, (_g_sfg_register)
    ld e, a
    ld a, (_g_sfg_slot)
    ld hl, #SFG_ADDRESS_REGISTER
    call WRSLT
  __endasm;

  while (sfg_read_status_register_local() & OPM_STATUS_BUSY);

  __asm
    ld a, (_g_sfg_value)
    ld e, a
    ld a, (_g_sfg_slot)
    ld hl, #SFG_DATA_REGISTER
    call WRSLT
  __endasm;
}

/* ------------------------------------------------------------------ */
/* Probe for a SFG-0x device.                                         */
/* ------------------------------------------------------------------ */
bool sfg_present(void)
{
  return find_device_in_slots(test_slot);
}

/* ------------------------------------------------------------------ */
/* Return a description of the SFG-0x device.                         */
/* ------------------------------------------------------------------ */
char *sfg_description(void)
{
  return "SFG-0x";
}

/* ------------------------------------------------------------------ */
/* Reset the SFG-0x device.                                           */
/* ------------------------------------------------------------------ */
void sfg_reset(void)
{
 uint8_t ch, slot;
 
  /* 1. Key-off every channel first, before any TL/EG-affecting writes.
    *    Writing the channel index with no M1/M2/C1/C2 bits set forces
    *    release on all four operators of that channel without retrigger. */
  for (ch = 0; ch < OPM_FM_CHANNELS; ch++)
      sfg_write_register_local(OPM_REG_KEY_ON, ch);

  /* 2. Silence routing: RL=00 (no output), FB=0, CON=0 on every channel. */
  for (ch = 0; ch < OPM_FM_CHANNELS; ch++)
    sfg_write_register_local(OPM_REG_FEEDBACK_CONNECTION + ch, 0x00);

  /* 3. Max-attenuate every operator's Total Level (32 slots: 8ch x 4op). */
  for (slot = 0; slot < OPM_OPERATOR_SLOTS; slot++)
    sfg_write_register_local(OPM_REG_TOTAL_LEVEL + slot, OPM_TOTAL_LEVEL_MAX);

  /* 4. Reset LFO phase, then clear test register. */
  sfg_write_register_local(OPM_REG_TEST, OPM_TEST_LFO_PHASE_RESET);
  sfg_write_register_local(OPM_REG_TEST, 0x00);

  sfg_write_register_local(OPM_REG_LFO_FREQUENCY, 0x00);
  sfg_write_register_local(OPM_REG_PMD_AMD, OPM_PMD_AMD_AMD_RESET);
  sfg_write_register_local(OPM_REG_PMD_AMD, OPM_PMD_AMD_PMD_RESET);
  sfg_write_register_local(OPM_REG_CONTROL_LFO_WAVEFORM, 0x00);

  /* 5. Noise off. */
  sfg_write_register_local(OPM_REG_NOISE, 0x00);

  /* 6. Zero remaining per-operator envelope/pitch registers for a fully
    *    deterministic state (not strictly required for silence, but
    *    avoids stale AR/D1R/D2R/RR/KS/MUL/DT1/DT2 bleeding into the
    *    next voice load). */
  for (slot = 0; slot < OPM_OPERATOR_SLOTS; slot++) {
    sfg_write_register_local(OPM_REG_DETUNE_MULTIPLE + slot, 0x00);
    sfg_write_register_local(OPM_REG_KEY_SCALE_ATTACK_RATE + slot, 0x00);
    sfg_write_register_local(OPM_REG_AMS_DECAY1_RATE + slot, 0x00);
    sfg_write_register_local(OPM_REG_DETUNE2_DECAY2_RATE + slot, 0x00);
    sfg_write_register_local(OPM_REG_DECAY1_LEVEL_RELEASE_RATE + slot, 0x00);
  }}
