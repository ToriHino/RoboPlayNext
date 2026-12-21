/*
 * Makoto.c - Driver for Makoto by Supersoniqs
 *
 * Makoto is a MSX sound expansion featuring a Yamaha YM2608 (OPNA) FM/SSG/ADPCM chip.
 *
 * The Makoto exposes the YM2608 through four consecutive MSX I/O ports:
 *   0x14: status 0 / address 0
 *   0x15: SSG, common, and FM data (bank 0)
 *   0x16: status 1 / address 1
 *   0x17: ADPCM and FM data (bank 1)
 */

#include "vis_hooks.h"

#include "makoto/Makoto.h"

static bool g_makoto_available = false;

/*
 * The timers only set a flag in status register 0 (bit 0 = Timer A, bit 1 =
 * Timer B); the IRQ enables in register 0x29 are never touched, so no interrupt
 * is raised.
 *
 * Register 0x27 is shared between the song (channel 3 mode) and the driver
 * (timer load/enable). Remember what was last written so a song write can't
 * switch the driver's timer off.
 */
static uint8_t g_makoto_shadow_27 = 0;

/* Wait until the YM2608 accepts another bus operation. */
static void makoto_wait_ready(void)
{
  while (makoto_status_0 & MAKOTO_STATUS_BUSY)
  {
    /* The chip clears BUSY when the current address/data cycle is complete. */
  }
}

/*
 * Bounded wait used only during detection. A missing device can leave the
 * input bus floating high, so detection must never enter an endless wait.
 */
static bool makoto_wait_ready_probe(void)
{
  uint16_t timeout = 0xFFFF;

  while (timeout--)
  {
    if (!(makoto_status_0 & MAKOTO_STATUS_BUSY))
    {
      return true;
    }
  }

  return false;
}

bool makoto_present(void)
{
  uint8_t device_id;

  g_makoto_available = false;
  g_makoto_shadow_27 = 0;

  if (!makoto_wait_ready_probe())
  {
    return false;
  }

  /* Address 0xFF on bank 0 selects the YM2608 device-identification read. */
  makoto_address_0 = 0xFF;

  if (!makoto_wait_ready_probe())
  {
    return false;
  }

  device_id = makoto_data_0;
  g_makoto_available = (device_id == MAKOTO_DEVICE_ID);

  return g_makoto_available;
}

bool makoto_is_available(void)
{
  return g_makoto_available;
}

uint8_t makoto_read_status_register_0(void)
{
  if (!g_makoto_available)
  {
    return 0xFF;
  }

  return makoto_status_0;
}

uint8_t makoto_read_status_register_1(void)
{
  if (!g_makoto_available)
  {
    return 0xFF;
  }

  return makoto_status_1;
}

/* ------------------------------------------------------------------ */
/* Internal register write: no availability check, no filtering.      */
/* Used by the driver itself (reset / setup).                         */
/* ------------------------------------------------------------------ */
void makoto_write_register_internal(const uint8_t bank, const uint8_t reg, const uint8_t value)
{
  if (bank == MAKOTO_BANK_0)
  {
    makoto_wait_ready();
    makoto_address_0 = reg;

    makoto_wait_ready();
    makoto_data_0 = value;

    if (reg == MAKOTO_REG_TIMER_CTRL)
    {
      g_makoto_shadow_27 = (uint8_t)(value & MAKOTO_TC_KEEP_MASK);
    }
  }
  else if (bank == MAKOTO_BANK_1)
  {
    makoto_wait_ready();
    makoto_address_1 = reg;

    makoto_wait_ready();
    makoto_data_1 = value;
  }
}

/* ------------------------------------------------------------------ */
/* Decide if a public write may reach the chip. May change *value.    */
/* Returns false when the write must be dropped.                      */
/* ------------------------------------------------------------------ */
static bool makoto_filter_write(const uint8_t bank, const uint8_t reg, uint8_t *value)
{
  if (bank == MAKOTO_BANK_0)
  {
    switch (reg)
    {
      case 0x24:                /* Timer A high */
      case 0x25:                /* Timer A low */
      case 0x26:                /* Timer B */
        return false;

      case 0x27:                /* Channel 3 mode + timer control */
        /* take the channel 3 mode from the song, keep the driver's timer load/enable bits */
        *value = (uint8_t)((*value & MAKOTO_TC_MODE_MASK) | (g_makoto_shadow_27 & 0x0Fu));
        return true;

      case 0x29:                /* 6-channel mode + IRQ enables */
        *value &= 0x80;         /* keep the OPNA mode, drop the IRQ enables */
        return true;

      case 0x2D:                /* Prescaler select */
      case 0x2E:
      case 0x2F:
        return false;           /* the host owns the chip clock */

      default:
        return true;
    }
  }

  /* Bank 1: ADPCM flag control (IRQ masks / flag reset) */
  if (reg == 0x10)
  {
    return false;
  }

  return true;
}

// /* ------------------------------------------------------------------ */
// /* Timer ticks needed for the given frequency (rounded), for a timer  */
// /* whose tick is 'div' master clocks.                                 */
// /* ------------------------------------------------------------------ */
// static uint32_t makoto_timer_ticks(const uint32_t div, const uint16_t deci_hz)
// {
//   const uint32_t denom = div * deci_hz;

//   return ((10UL * MAKOTO_CLOCK_HZ) + (denom >> 1)) / denom;
// }

// /* ------------------------------------------------------------------ */
// /* Reset the OPN timer flags (both A and B), keeping the running      */
// /* timer configuration.                                               */
// /* ------------------------------------------------------------------ */
// void makoto_reset_timer_flag(void)
// {
//   if (!g_makoto_available)
//   {
//     return;
//   }

//   makoto_write_register_internal(MAKOTO_BANK_0, MAKOTO_REG_TIMER_CTRL,
//                                  (uint8_t)(g_makoto_shadow_27 | MAKOTO_TC_RESET_FLAGS));
// }

// /* ------------------------------------------------------------------ */
// /* Stop the OPN timer.                                                */
// /* ------------------------------------------------------------------ */
// void makoto_stop_timer(void)
// {
//   if (!g_makoto_available)
//   {
//     return;
//   }

//   /* Unload and disable both timers, keep the channel 3 mode, clear pending flags. */
//   makoto_write_register_internal(MAKOTO_BANK_0, MAKOTO_REG_TIMER_CTRL,
//                                  (uint8_t)((g_makoto_shadow_27 & MAKOTO_TC_MODE_MASK) | MAKOTO_TC_RESET_FLAGS));
// }

// /* ------------------------------------------------------------------ */
// /* Configure the OPN timer to set its status flag at the given        */
// /* frequency. 'deci_hz' is in units of 0.1 Hz; 0 stops the timer.      */
// /*                                                                    */
// /* Timer A is used when the period fits (>= ~54.3 Hz at 8 MHz), as    */
// /* its 18 us resolution is much finer. Slower rates use Timer B       */
// /* (288 us resolution, down to ~13.6 Hz).                             */
// /* ------------------------------------------------------------------ */
// void makoto_set_timer(const uint16_t deci_hz)
// {
//   uint32_t ticks;
//   uint8_t control;

//   if (!g_makoto_available)
//   {
//     return;
//   }

//   if (deci_hz == 0)
//   {
//     makoto_stop_timer();
//     return;
//   }

//   /* Reconfigure from a clean, stopped state. */
//   makoto_stop_timer();

//   ticks = makoto_timer_ticks(MAKOTO_TIMER_A_DIV, deci_hz);
//   if (ticks <= 1024UL)
//   {
//     uint16_t timer_a;

//     if (ticks == 0UL)
//     {
//       ticks = 1UL;
//     }

//     timer_a = (uint16_t)(1024UL - ticks);
//     makoto_write_register_internal(MAKOTO_BANK_0, MAKOTO_REG_TIMER_A_HI, (uint8_t)(timer_a >> 2));
//     makoto_write_register_internal(MAKOTO_BANK_0, MAKOTO_REG_TIMER_A_LO, (uint8_t)(timer_a & 0x03u));

//     control = MAKOTO_TC_LOAD_A | MAKOTO_TC_ENABLE_A;
//   }
//   else
//   {
//     ticks = makoto_timer_ticks(MAKOTO_TIMER_B_DIV, deci_hz);
//     if (ticks > 256UL)
//     {
//       ticks = 256UL;
//     }

//     makoto_write_register_internal(MAKOTO_BANK_0, MAKOTO_REG_TIMER_B, (uint8_t)(256UL - ticks));

//     control = MAKOTO_TC_LOAD_B | MAKOTO_TC_ENABLE_B;
//   }

//   /* Start the timer (flag set only, no IRQ) and clear any stale flag. */
//   makoto_write_register_internal(MAKOTO_BANK_0, MAKOTO_REG_TIMER_CTRL,
//                                  (uint8_t)((g_makoto_shadow_27 & MAKOTO_TC_MODE_MASK) | control | MAKOTO_TC_RESET_FLAGS));
// }

/* ------------------------------------------------------------------ */
/* Public register write: filtered.                                   */
/* ------------------------------------------------------------------ */
void makoto_write_register(const uint8_t bank, const uint8_t reg, const uint8_t value)
{
  uint8_t filtered = value;

  if (!g_makoto_available)
  {
    return;
  }

  if (!makoto_filter_write(bank, reg, &filtered))
  {
    return;
  }

  /* Visualizer: the mask and register filter are in the macros */
  if (bank == MAKOTO_BANK_0)
  {
    VIS_OPNA0(reg, filtered);
  }
  else
  {
    VIS_OPNA1(reg, filtered);
  }

  makoto_write_register_internal(bank, reg, filtered);  
}

uint8_t makoto_read_ssg_register(const uint8_t reg)
{
  if (!g_makoto_available || reg > 0x0F)
  {
    return 0xFF;
  }

  makoto_wait_ready();
  makoto_address_0 = reg;

  makoto_wait_ready();
  return makoto_data_0;
}

void makoto_write_fm_register(const uint8_t bank, const uint8_t reg, const uint8_t value)
{
  /* FM register writes use the same address/data protocol as other banks. */
  if (reg < 0x21 || reg > 0xB6)
  {
    return;
  }

  /* Common FM registers (0x21-0x2F) exist only in bank 0. */
  if (bank == MAKOTO_BANK_1 && reg < 0x30)
  {
    return;
  }

  makoto_write_register(bank, reg, value);
}

void makoto_write_ssg_register(const uint8_t reg, const uint8_t value)
{
  if (reg > 0x0F)
  {
    return;
  }

  makoto_write_register(MAKOTO_BANK_0, reg, value);
}

void makoto_write_adpcm_register(const uint8_t reg, const uint8_t value)
{
  if (reg > 0x10)
  {
    return;
  }

  makoto_write_register(MAKOTO_BANK_1, reg, value);
}

void makoto_write_adpcm_data(const uint8_t *const data, const uint16_t size)
{
  uint16_t i;

  if (!g_makoto_available || data == 0 || size == 0)
  {
    return;
  }

  /* Select ADPCM-DATA once; subsequent bytes use the bank-1 data port. */
  makoto_wait_ready();
  makoto_address_1 = 0x08;

  for (i = 0; i < size; i++)
  {
    makoto_wait_ready();
    makoto_data_1 = data[i];
  }
}