/*
 * SFG-0x.c - Driver for the Yamaha SFG-05 and SFG-01 devices.
 *
 * The Yamaha SFG-05 and SFG-01 are MSX sound expansions featuring a Yamaha YM2151 (OPM) chip.
 * Next to that they also feature a MIDI interface to drive MIDI devices but this is not supported
 * by this driver.
 */

#include "vis_hooks.h"

#include "opm.h"
#include "msx_devices_availability.h"
#include "sfg/SFG-0x.h"

#define SFG_STATUS_REGISTER  0x3FF1
#define SFG_ADDRESS_REGISTER 0x3FF0
#define SFG_DATA_REGISTER    0x3FF1
#define SFG_BUSY_MAX_POLLS   0xFFFF

/* ------------------------------------------------------------------ */
/* Global state                                                       */
/* ------------------------------------------------------------------ */
uint8_t    g_sfg_slot;
sfg_chip_t g_sfg_chip;

static uint8_t g_sfg_register;
static uint8_t g_sfg_value;

static uint8_t g_sfg_timer_run = 0; /* LOAD|IRQEN bits of the running timer, 0 = stopped */

/* ------------------------------------------------------------------ */
/* Write directly to a register of the SFG-0x device.                 */
/* ------------------------------------------------------------------ */
void sfg_write_register_internal(uint8_t reg, uint8_t value)
{
  g_sfg_register = reg;
  g_sfg_value    = value;

  // clang-format off
  __asm
    ld a, (_g_sfg_register)
    ld e, a
    ld a, (_g_sfg_slot)
    ld hl, #SFG_ADDRESS_REGISTER
    call WRSLT
  __endasm;
  // clang-format on

  uint16_t polls = SFG_BUSY_MAX_POLLS;
  while (polls && (sfg_read_status_register() & OPM_STATUS_BUSY))
  {
    polls--;
  }

  if (!polls)
  {
    return;
  }

  // clang-format off
  __asm
    ld a, (_g_sfg_value)
    ld e, a
    ld a, (_g_sfg_slot)
    ld hl, #SFG_DATA_REGISTER
    call WRSLT
  __endasm;
  // clang-format on
}

/* ------------------------------------------------------------------ */
/* Read the status register of the SFG-0x device.                     */
/* ------------------------------------------------------------------ */
static uint8_t sfg_read_status_register_slot(void) __naked
{
  // clang-format off
  __asm
    ld   hl, #SFG_STATUS_REGISTER
    ld   a, (_g_sfg_slot)
    call RDSLT
    ret
  __endasm;
  // clang-format on
}

uint8_t sfg_read_status_register(void)
{
  return sfg_read_status_register_slot();
}

/* ------------------------------------------------------------------ */
/* Reset the OPM timer flags.                                         */
/* ------------------------------------------------------------------ */
void sfg_reset_timer_flag(void)
{
  if (g_msx_devices_availability.sfg_available && g_sfg_timer_run)
  {
    sfg_write_register_internal(OPM_REG_TIMER, g_sfg_timer_run | OPM_RESET_A | OPM_RESET_B);
  }
}

/* ------------------------------------------------------------------ */
/* Configure OPM timer registers to generate an IRQ at the given      */
/* frequency (Hz).                                                    */
/* ------------------------------------------------------------------ */
void sfg_set_timer(const uint16_t deci_hz)
{
  uint16_t count;

  if (!g_msx_devices_availability.sfg_available) return;

  if (deci_hz == 0)
  {
    sfg_stop_timer();
    return;
  }

  if (deci_hz >= 547) /* >= 54.7 Hz: timer A */
  {
    count = (uint16_t) ((559304UL + (deci_hz >> 1)) / deci_hz); /* fM / (64 * Hz) */
    if (count > 1024) count = 1024;
    count = 1024 - count; /* 10-bit start value */
    sfg_write_register_internal(OPM_REG_CLKA1, (uint8_t) (count >> 2));
    sfg_write_register_internal(OPM_REG_CLKA2, (uint8_t) (count & 3));
    g_sfg_timer_run = OPM_LOAD_A | OPM_IRQEN_A;
  }
  else /* below that: timer B */
  {
    uint16_t divider = (g_sfg_chip == SFG_CHIP_OPP) ? 17478UL : 34956UL;
    count            = (uint16_t) ((divider + (deci_hz >> 1)) / deci_hz); /* fM / (1024 * Hz) */
    if (count > 256) count = 256;
    sfg_write_register_internal(OPM_REG_CLKB, (uint8_t) (256 - count));
    g_sfg_timer_run = OPM_LOAD_B | OPM_IRQEN_B;
  }

  sfg_write_register_internal(OPM_REG_TIMER, g_sfg_timer_run | OPM_RESET_A | OPM_RESET_B);
}

/* ------------------------------------------------------------------ */
/* Stop the OPM timer.                                                */
/* ------------------------------------------------------------------ */
void sfg_stop_timer(void)
{
  g_sfg_timer_run = 0;
  if (g_msx_devices_availability.sfg_available)
  {
    sfg_write_register_internal(OPM_REG_TIMER,
                                OPM_RESET_A | OPM_RESET_B); /* stops both, clears flags */
  }
}

/* ------------------------------------------------------------------ */
/* Write to a register of the SFG-0x device.                          */
/* ------------------------------------------------------------------ */
void sfg_write_register(uint8_t reg, uint8_t value)
{
  if (!g_msx_devices_availability.sfg_available) return;

  if (reg >= OPM_REG_CLKA1 && reg <= OPM_REG_TIMER) return;

  VIS_OPM(reg, value);

  sfg_write_register_internal(reg, value);
}
