/* vis.c - renderer */

#pragma codeseg CODE_PAGE_1
#pragma constseg CODE_PAGE_1

 #include "vdp_text80.h"

 #include "vis_log.h"
 #include "vis_hooks.h"
 #include "visualizer.h"

#define COLS       80
#define VIS_LEFT   20
#define VIS_WIDTH  44
#define NAME_TBL   0x0000
#define GLYPH_BASE VIS_GLYPH_BASE
#define STEPS      (VIS_BAR_H * 8)
#define ALL_ROWS   ((1 << VIS_BAR_H) - 1)

#define VIS_TARGET_HZ 50

uint8_t __at(VIS_BUFFER)                  vis_level[VIS_MAX_CH];
uint8_t __at(VIS_BUFFER + VIS_MAX_CH)     vis_rate[VIS_MAX_CH];
uint8_t __at(VIS_BUFFER + 2 * VIS_MAX_CH) vis_floor[VIS_MAX_CH];

static uint8_t col_slot [COLS];   /* vis_level[] index */
static uint8_t col_gbase[COLS];   /* first glyph code of this column's style */
static uint8_t col_x    [COLS];   /* absolute screen column */
static uint8_t col_h    [COLS];   /* drawn height, 0..STEPS */
static uint8_t shadow[VIS_BAR_H * COLS];
static uint8_t ncols, top, left, width, clear_width, dirty, active;   /* active: a layout is on screen */

static uint8_t vis_div = 1, vis_cnt = 1;

void vis_set_rate(uint16_t deci_hz)
{
  vis_div = (deci_hz >= 2 * VIS_TARGET_HZ * 10) ? (uint8_t)(deci_hz / (VIS_TARGET_HZ * 10)) : 1;
  vis_cnt = 1;
}

static void clear_shadow(void)
{
  uint16_t j;                   /* 16-bit: sizeof shadow (320) does not fit a uint8_t counter */
  for (j = 0; j < sizeof shadow; j++) shadow[j] = ' ';
}

static void flush(uint8_t x0, uint8_t w)
{
    uint8_t r, m = dirty;
    for (r = 0; r < VIS_BAR_H; r++, m >>= 1)
        if (m & 1)
            vdp_ram_to_vram(NAME_TBL + (top + r) * COLS + x0, shadow + r * COLS + x0, w);
    dirty = 0;
}

static void set_col(uint8_t c, uint8_t h_new)
{
  uint8_t h_old = col_h[c];
  uint8_t lo, hi, r, base, ch;

  if (h_new == h_old) return;
  col_h[c] = h_new;

  lo = (h_new < h_old ? h_new : h_old) >> 3;
  hi = (h_new > h_old ? h_new : h_old) >> 3;
  if (hi >= VIS_BAR_H) hi = VIS_BAR_H - 1;

  for (r = lo; r <= hi; r++)                    /* r counts from the bottom */
  {
    base = r << 3;
    if      (h_new >= base + 8) ch = col_gbase[c] + 7;
    else if (h_new >  base)     ch = col_gbase[c] + (h_new - base) - 1;
    else                        ch = ' ';
    shadow[(VIS_BAR_H - 1 - r) * COLS + col_x[c]] = ch;
    dirty |= 1 << (VIS_BAR_H - 1 - r);         /* screen row, top = bit 0 */
  }
}

static void print_voice_number(uint8_t x, uint8_t voice)
{
  char text[2];
  uint8_t len;

  if (voice >= 10) {
    text[0] = '0' + voice / 10;
    text[1] = '0' + voice % 10;
    len = 2;
    if (x > 0) x--;
  }
  else
  {
    text[0] = '0' + voice;
    len = 1;
  }

  vdp_locate(x, top + VIS_BAR_H);
  vdp_print(len, text);
}

static uint8_t decay(uint8_t s)   /* hooks and vis_tick run in the same context (main loop) */
{
  uint8_t lv = vis_level[s], f = vis_floor[s], r = vis_rate[s];
  if (lv > f) {                                 /* above the floor: fall by the rate, but stop at the floor */
    lv = (lv - f > r) ? lv - r : f;
    vis_level[s] = lv;
  }
  return lv;
}

void vis_tick(void)
{
  if(--vis_cnt != 0) return;                              /* limit updates to target rate */
  vis_cnt = vis_div;

  if (g_vis_log_wp == g_vis_log_buf && g_vis_idle) return;      /* nothing logged, nothing moving: no page swap */
  vis_replay();                                           /* replay the log, empty it */

  uint8_t i, s, busy = 0;
  for (i = 0; i < ncols; i++)
  {
    s = col_slot[i];
    set_col(i, decay(s) >> VIS_LEVEL_SHIFT);
    if (vis_rate[s] && vis_level[s] > vis_floor[s]) busy = 1;   /* still falling: the next tick will change something */
  }
  if (dirty) flush(left, width);
  g_vis_idle = !busy;                                 /* held (rate 0) or zero bars: ticks without new writes need no page swap */
}

void vis_reset(void)
{
  uint8_t i;
  for (i = 0; i < VIS_MAX_CH; i++) { vis_level[i] = 0; vis_rate[i] = VIS_RATE_REL; vis_floor[i] = 0; }

  vis_opl_reset();
  vis_opm_reset();
  vis_opll_reset();
  vis_scc_reset();
  vis_psg_reset();
  vis_opl4w_reset();
  vis_saa_reset();
  vis_sid_reset();
  vis_midi_reset();
  vis_opna_reset();

  /* Bars may still be on screen: let the next tick clear them */
  g_vis_idle = 0;
}

uint8_t vis_init(const vis_group_t *g, uint8_t n, uint8_t top_row)
{
  uint8_t i, c, x, len, voice, w = 0;

  g_vis_log_wp = g_vis_log_buf;                               /* pending writes belong to the new song */
  for (i = 0; i < n; i++) w += g[i].count + (i ? 1 : 0);
  if (w > VIS_WIDTH) { g_vis_log_mask = 0; return 0; }

  top = top_row; width = w; clear_width = w; left = VIS_LEFT + ((VIS_WIDTH - w) >> 1);
  clear_shadow();

  x = left; ncols = 0;
  for (i = 0; i < n; i++)
  {
    for (c = 0; c < g[i].count; c++, ncols++)
    {
      col_slot [ncols] = g[i].first + c;
      col_gbase[ncols] = GLYPH_BASE + g[i].style * 8;
      col_x    [ncols] = x + c;
      col_h    [ncols] = 0;
    }
    for (len = 0; g[i].label[len] && len < COLS - x; len++) ;
    if (x - left + len > clear_width) clear_width = x - left + len;
    vdp_locate(x, top + VIS_BAR_H + 1);
    vdp_print(len, g[i].label);
    if (g[i].count)
    {
      print_voice_number(x, 1);
      for (voice = 10; voice < g[i].count; voice += 10)
        print_voice_number(x + voice - 1, voice);
      if (g[i].count > 1 && g[i].count % 10)
        print_voice_number(x + g[i].count - 1, g[i].count);
    }
    x += g[i].count + 1;
  }

  vis_reset();
  dirty = ALL_ROWS;
  flush(left, width);
  active = 1;
  g_vis_idle = 1;                                 /* blank bars drawn, nothing to do until a write arrives */
  return w;
}

void vis_off(void)
{
  g_vis_log_mask = 0;
  g_vis_log_wp   = g_vis_log_buf;

  if (active)
  {
    uint8_t row;
    for (row = 0; row < VIS_BAR_H + 2; row++)
    {
      vdp_locate(left, top + row);
      vdp_hline(clear_width, ' ');
    }
    active = 0;
  }
  ncols = 0;
  g_vis_idle = 1;
}

void vis_replay(void)
{
  const uint8_t *p   = g_vis_log_buf;
  const uint8_t *end = g_vis_log_wp;
  uint8_t tag, reg, val;

  while (p != end)
  {                          /* strictly in write order: key-off/key-on pairs stay intact */
    tag = *p++; reg = *p++; val = *p++;
    switch (tag)
    {
      case VIS_T_OPL0:  vis_opl  (0, reg, val); break;
      case VIS_T_OPL1:  vis_opl  (1, reg, val); break;
      case VIS_T_OPLL:  vis_opll (reg, val);    break;
      case VIS_T_OPM:   vis_opm  (reg, val);    break;
      case VIS_T_OPL4W: vis_opl4w(reg, val);    break;
      case VIS_T_PSG0:  vis_psg  (0, reg, val); break;
      case VIS_T_PSG1:  vis_psg  (1, reg, val); break;
      case VIS_T_SCC:   vis_scc  (reg, val);    break;   /* reg already in SCC offsets (SCC+ is converted when logged) */
      case VIS_T_SAA:   vis_saa  (reg, val);    break;
      case VIS_T_SID:   vis_sid  (reg, val);    break;
      case VIS_T_ADPCM: vis_adpcm(reg, val);    break;
      case VIS_T_MIDI:  vis_midi (reg);         break;
      case VIS_T_OPNA0: vis_opna (0, reg, val); break;
      case VIS_T_OPNA1: vis_opna (1, reg, val); break;

      default: break;
    }
  }
  g_vis_log_wp = g_vis_log_buf;
}
