/* opl_timer.c */
#include "opl.h"
#include "opl_timer.h"

void opl_timer_config(const uint16_t deci_hz, uint8_t *reg, uint8_t *value, uint8_t *control)
{
  uint16_t count;

  if (deci_hz > 500)                            /* above 50 Hz: timer 1, 80 us per step */
  {
    count = (uint16_t)(125000UL / deci_hz);     /* (1000 / Hz) / 0.08 = 12500 / Hz; < 250 here */
    *reg     = OPL_REG_TIMER1;
    *control = OPL_TIMER2_MASK | OPL_TIMER1_START;
  }
  else                                          /* 50 Hz or lower: timer 2, 320 us per step */
  {
    count = 31250U / deci_hz;                   /* (1000 / Hz) / 0.32 = 3125 / Hz */
    if (count > 255) count = 255;               /* the old cast wrapped below ~1.2 Hz */
    *reg     = OPL_REG_TIMER2;
    *control = OPL_TIMER1_MASK | OPL_TIMER2_START;
  }

  *value = (uint8_t)(255 - count);
}