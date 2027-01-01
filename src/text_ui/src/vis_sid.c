/* vis_sid.c - SID (MOS 6581 / 8580, e.g. PlaySoniq) hook: 3 voices per bank.
 *
 * Each voice follows its ADSR envelope: gate on starts at the peak (master volume), falls to the
 * sustain level over the decay time and holds there; gate off falls to zero over the release time.
 * The attack time is not modelled (the bar jumps to the peak), and AD/SR rewritten while a note is
 * held only take effect at the next gate-on.  Volume changes also apply from the next gate-on. */

#pragma codeseg CODE_PAGE_1

#include <string.h>

#include "visualizer.h"
#include "vis_hooks.h"

#ifndef VIS_TICK_HZ
#define VIS_TICK_HZ 60
#endif

/* Decay / release times of the SID for a full-scale (255 -> 0) fall, in ms, per nibble (3x the
   attack times). Bar units per tick for a full-scale fall = 255 * 1000 / (ms * tick rate), at most
   255; scaled() below makes sure a fall is never slower than 1 per tick (the slowest the bars can
   show). */
#define SID_RATE(ms)                                                                               \
  ((uint8_t) ((255000UL / ((unsigned long) (ms) * VIS_TICK_HZ)) > 255UL                            \
                  ? 255                                                                            \
                  : (255000UL / ((unsigned long) (ms) * VIS_TICK_HZ))))
static const uint8_t sid_rate[16] = {
    SID_RATE(6),    SID_RATE(24),   SID_RATE(48),    SID_RATE(72),   SID_RATE(114),  SID_RATE(168),
    SID_RATE(204),  SID_RATE(240),  SID_RATE(300),   SID_RATE(750),  SID_RATE(1500), SID_RATE(2400),
    SID_RATE(3000), SID_RATE(9000), SID_RATE(15000), SID_RATE(24000)};

/* Stride padded 3 -> 4 so the voice index is a shift. Voice 3 is unused. */
static uint8_t sid_ctrl[2][4]; /* control registers 0x04, 0x0B, 0x12 */
static uint8_t sid_ad[2][4];   /* attack / decay  0x05, 0x0C, 0x13 */
static uint8_t sid_sr[2][4];   /* sustain / release 0x06, 0x0D, 0x14 */
static uint8_t
    sid_on[2][4]; /* voice currently sounding (gate on, waveform selected, not test, not muted) */
static uint8_t sid_peak[2][4]; /* bar level at gate-on, scales the fall rates */
static uint8_t sid_route[2];   /* 0x17: filter routing (bit 2 = voice 3) */
static uint8_t sid_mode[2];    /* 0x18: bit 7 = voice 3 off, bits 3..0 = master volume */

/* a full-scale fall rate scaled to a bar that only reaches 'peak'; never 0 */
static uint8_t scaled(uint8_t rate, uint8_t peak)
{
  uint8_t r = (uint8_t) (((uint16_t) rate * peak) >> 8);
  return r ? r : 1;
}

static void sid_update(uint8_t bank, uint8_t v)
{
  uint8_t c = sid_ctrl[bank][v], slot = VIS_SID_BASE + bank * 3 + v, on, peak;

  on = (c & 0x01) && (c & 0xF0) && !(c & 0x08); /* gate, a waveform, not TEST */
  if (v == 2 && (sid_mode[bank] & 0x80) && !(sid_route[bank] & 0x04))
    on = 0; /* voice 3 muted (3OFF) unless it goes through the filter */

  if (on && !sid_on[bank][v])
  { /* gate on: attack (instant) to the peak, then decay to sustain */
    peak              = (sid_mode[bank] & 0x0F) * 17;
    sid_peak[bank][v] = peak;
    vis_trigger(slot, peak);
    vis_floor[slot] = (uint8_t) (((uint16_t) peak * ((sid_sr[bank][v] >> 4) * 17 + 1)) >> 8);
    vis_rate[slot]  = scaled(sid_rate[sid_ad[bank][v] & 0x0F], peak);
  }
  else if (!on && sid_on[bank][v])
  { /* gate off: release to zero */
    vis_floor[slot] = 0;
    vis_rate[slot]  = scaled(sid_rate[sid_sr[bank][v] & 0x0F], sid_peak[bank][v]);
  }
  sid_on[bank][v] = on;
}

void vis_sid(uint8_t reg, uint8_t val)
{
  uint8_t bank = 0, v, k;

  if (reg >= 0x20 && reg <= 0x38)
  {
    bank = 1;
    reg  = (uint8_t) (reg - 0x20);
  }
  else if (reg > 0x18)
    return;

  if (reg < 4) return; /* voice 1 frequency, pulse width */
  if (reg <= 6)
  {
    v = 0;
    k = reg - 4;
  }
  else if (reg < 0x0B)
    return; /* voice 2 frequency, pulse width */
  else if (reg <= 0x0D)
  {
    v = 1;
    k = reg - 0x0B;
  }
  else if (reg < 0x12)
    return; /* voice 3 frequency, pulse width */
  else if (reg <= 0x14)
  {
    v = 2;
    k = reg - 0x12;
  }
  else if (reg == 0x17)
  {
    sid_route[bank] = val;
    sid_update(bank, 2);
    return;
  }
  else if (reg == 0x18)
  {
    sid_mode[bank] = val;
    sid_update(bank, 2);
    return;
  }
  else
    return; /* filter cut-off, paddles, read-only registers */

  if (k == 0)
  {
    sid_ctrl[bank][v] = val;
    sid_update(bank, v);
  }
  else if (k == 1)
    sid_ad[bank][v] = val;
  else
    sid_sr[bank][v] = val;
}

void vis_sid_reset(void) /* called from vis_hook_reset() */
{
  uint8_t bank;
  memset(sid_ctrl, 0, sizeof sid_ctrl);
  memset(sid_ad, 0, sizeof sid_ad);
  memset(sid_sr, 0, sizeof sid_sr);
  memset(sid_on, 0, sizeof sid_on);
  memset(sid_peak, 0, sizeof sid_peak);
  for (bank = 0; bank < 2; bank++)
    sid_route[bank] = sid_mode[bank] =
        0; /* volume 0 until the tune sets it, as after a chip reset */
}
