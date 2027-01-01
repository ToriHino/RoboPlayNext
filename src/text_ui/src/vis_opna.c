/* vis_opna.c - visualizer hook for the YM2608 (OPNA): 6 FM, 3 SSG, 6 rhythm (ADPCM-A), 1 ADPCM-B.
 *
 * Replayed from vis_replay() in write order. Only the registers the Makoto driver logs
 * arrive here (see makoto_vis_log in Makoto.c).
 */

#pragma codeseg CODE_PAGE_1

#include <stdint.h>
#include <string.h>

#include "visualizer.h"
#include "vis_hooks.h"

#define OPNA_FM  (VIS_OPNA_BASE + 0)
#define OPNA_SSG (VIS_OPNA_BASE + 6)
#define OPNA_RHY (VIS_OPNA_BASE + 9)
#define OPNA_PCM (VIS_OPNA_BASE + 15)

static uint8_t fm_tl[6][4]; /* total level per channel, in register order: op1, op3, op2, op4 */
static uint8_t fm_alg[6];
static uint8_t fm_on[6];
static uint8_t ssg_vol[3];
static uint8_t ssg_mix;
static uint8_t ssg_last[3];
static uint8_t rhy_level[6];
static uint8_t pcm_level;

/* Carrier operators per algorithm, as a mask over the register order above */
static const uint8_t carrier_mask[8] = {8, 8, 8, 8, 12, 14, 14, 15};

void vis_opna_reset(void)
{
  memset(fm_tl, 0x7F, sizeof fm_tl);
  memset(fm_alg, 0, sizeof fm_alg);
  memset(fm_on, 0, sizeof fm_on);
  memset(rhy_level, 0, sizeof rhy_level);
  memset(ssg_vol, 0, sizeof ssg_vol);
  memset(ssg_last, 0, sizeof ssg_last);
  ssg_mix   = 0xFF;
  pcm_level = 0;
}

/* Loudest carrier decides the bar: level 0..254 from the lowest total level */
static uint8_t fm_level(uint8_t c)
{
  uint8_t mask = carrier_mask[fm_alg[c]];
  uint8_t tl   = 0x7F;
  uint8_t s;

  for (s = 0; s < 4; s++)
    if ((mask & (1 << s)) && fm_tl[c][s] < tl) tl = fm_tl[c][s];

  return (uint8_t) ((0x7F - tl) << 1);
}

static void ssg_update(uint8_t c)
{
  uint8_t v  = ssg_vol[c];
  uint8_t lv = 0;

  /* Audible when there is a volume and the tone or the noise is enabled (mixer bits are inverted)
   */
  if (v && (!(ssg_mix & (1 << c)) || !(ssg_mix & (8 << c))))
    lv = (v & 0x10) ? 0xF0 : (uint8_t) ((v & 0x0F) << 4); /* envelope mode is shown as full */

  if (lv == ssg_last[c]) return;
  ssg_last[c] = lv;

  if (lv)
    vis_trigger(OPNA_SSG + c, lv);
  else
    vis_release(OPNA_SSG + c);
}

void vis_opna(uint8_t bank, uint8_t reg, uint8_t val)
{
  uint8_t c, i;

  /* FM total level and algorithm exist in both banks (channels 1-3 and 4-6) */
  if ((reg >= 0x40 && reg <= 0x4E) || (reg >= 0xB0 && reg <= 0xB2))
  {
    c = reg & 3;
    if (c == 3) return;
    if (bank) c += 3;

    if (reg < 0x50)
      fm_tl[c][(reg >> 2) & 3] = val & 0x7F;
    else
      fm_alg[c] = val & 7;

    if (fm_on[c]) vis_trigger(OPNA_FM + c, fm_level(c));
    return;
  }

  if (bank)
  {
    /* ADPCM-B */
    if (reg == 0x0B)
      pcm_level = val;
    else if (reg == 0x00)
    {
      if (val & 0x80)
        vis_trigger(OPNA_PCM, pcm_level ? pcm_level : 0xFF);
      else if (val & 0x01)
        vis_release(OPNA_PCM);
    }
    return;
  }

  if (reg >= 0x07 && reg <= 0x0A)
  {
    if (reg == 0x07)
    {
      ssg_mix = val;
      for (c = 0; c < 3; c++)
        ssg_update(c);
    }
    else
    {
      c          = reg - 0x08;
      ssg_vol[c] = val & 0x1F;
      ssg_update(c);
    }
  }
  else if (reg == 0x28)
  {
    /* Key on/off: bits 0-2 channel (0-2, 4-6), bits 4-7 operators */
    c = val & 7;
    if ((c & 3) == 3) return;
    if (c & 4) c--;

    if (val & 0xF0)
    {
      fm_on[c] = 1;
      vis_trigger(OPNA_FM + c, fm_level(c));
    }
    else
    {
      fm_on[c] = 0;
      vis_release(OPNA_FM + c);
    }
  }
  else if (reg >= 0x18 && reg <= 0x1D)
  {
    rhy_level[reg - 0x18] = (val & 0x1F) << 3;
  }
  else if (reg == 0x10)
  {
    /* Rhythm key: bit 7 set = dump (key off) the selected instruments, clear = key on */
    for (i = 0; i < 6; i++)
    {
      if (!(val & (1 << i))) continue;

      if (val & 0x80)
        vis_release(OPNA_RHY + i);
      else
      {
        vis_trigger(OPNA_RHY + i, rhy_level[i] ? rhy_level[i] : 0xF8);
        vis_release(OPNA_RHY + i); /* one-shot samples: let the bar fall at once */
      }
    }
  }
}