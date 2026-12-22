/*
 * SOK (SOKSOFT / Koustracker, YM2413 OPLL) player for RoboPlay.
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "player_interface.h"
#include "sok.h"

/* =========================================================
 * RoboPlay player interface
 * ========================================================= */

/* =========================================================
 * Player interface: get_player_info
 *
 * Return a short string identifying this player implementation.
 * ========================================================= */
const char *get_player_info(void)
{
  return "KousTracker player V1.0 by RoboSoft";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
const char *get_song_title(void)
{
  return g_title;
}

/* =========================================================
 * Player interface: get_song_author
 *
 * Return the author of the currently loaded song.
 * ========================================================= */
const char *get_song_author(void)
{
  return g_author;
}

/* =========================================================
 * Player interface: get_song_description
 *
 * Return the description of the currently loaded song.
 * ========================================================= */
const char *get_song_description(void)
{
  return "-";
}

/* =========================================================
 * Player interface: get_subsongs
 *
 * Returns the number of subsongs in the currently loaded file.
 * Note: This format does not support subsongs, so this function
 * returns a fixed value of 0.
 * ========================================================= */
uint8_t get_subsongs(void)
{
  return 1u;
}

/* =========================================================
 * Player interface: get_refresh_rate
 *
 * Returns the playback refresh rate required by this player in Hz.
 * ========================================================= */
float get_refresh_rate(void)
{
  return 60.0f;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified SNG file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char *const file_name)
{
  uint8_t  hdr[SOK_BLOAD_HDR_LEN];
  uint16_t start_addr;
  uint16_t end_addr;
  uint16_t read_len;
  uint16_t blk;

  g_player_interface->use_audio_type(AUDIO_TYPE_OPLL);

  g_song_segment = g_player_interface->memory_get_initial_segment();
  g_player_interface->memory_activate_segment(g_song_segment);

  g_player_interface->file_open(file_name);
  if (g_player_interface->file_read(hdr, SOK_BLOAD_HDR_LEN) != SOK_BLOAD_HDR_LEN)
  {
    g_player_interface->file_close();
    return false;
  }

  if (hdr[0] == 0xFEu)
  {
    start_addr = (uint16_t) hdr[1] | ((uint16_t) hdr[2] << 8);
    end_addr   = (uint16_t) hdr[3] | ((uint16_t) hdr[4] << 8);
    if (end_addr < start_addr)
    {
      g_player_interface->file_close();
      return false;
    }
    read_len = (uint16_t) (end_addr - start_addr + 1u);
  }
  else
  {
    uint32_t total = g_player_interface->file_seek(0, FILE_SEEK_END);
    g_player_interface->file_seek(0, FILE_SEEK_START);
    if (total < (SOK_SONG_BASE + 4u) || total > SONG_DATA_SIZE)
    {
      g_player_interface->file_close();
      return false;
    }
    read_len = (uint16_t) total;
  }

  if (read_len < (SOK_SONG_BASE + 4u) || read_len > SONG_DATA_SIZE)
  {
    g_player_interface->file_close();
    return false;
  }

  g_payload_len = g_player_interface->file_read_to_segment(0u, read_len);
  g_player_interface->file_close();
  if (g_payload_len < (SOK_SONG_BASE + 4u))
  {
    return false;
  }

  sok_copy_trimmed_field(g_title, SONG_BASE + SOK_TITLE_OFFSET, SOK_META_LEN);
  sok_copy_trimmed_field(g_author, SONG_BASE + SOK_AUTHOR_OFFSET, SOK_META_LEN);

  /* blocks are [next-block offset (rel. to base)][stream data...],
     chained from base+2; the chain ends at a block whose first word is 0. */
  g_stream_count = 0u;
  blk            = (uint16_t) (SOK_SONG_BASE + 2u);
  for (;;)
  {
    uint16_t next;

    if ((uint16_t) (blk + 2u) > g_payload_len)
    {
      break;
    }
    g_stream_start[g_stream_count++] = (uint16_t) (blk + 2u);
    if (g_stream_count >= SOK_MAX_STREAMS)
    {
      break;
    }

    next = (uint16_t) (SOK_SONG_BASE +
                       ((uint16_t) SONG_BASE[blk] | ((uint16_t) SONG_BASE[blk + 1u] << 8)));
    if (next <= blk || (uint16_t) (next + 2u) > g_payload_len)
    {
      break;
    }
    if ((SONG_BASE[next] | SONG_BASE[next + 1u]) == 0u)
    {
      break;
    }
    blk = next;
  }

  return g_stream_count != 0u;
}

/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(const uint8_t subsong)
{
  uint8_t i;

  (void) subsong;
  g_player_interface->memory_activate_segment(g_song_segment);

  sok_silence();
  sok_reset_state();

  for (i = 0u; i < g_stream_count; i++)
  {
    g_ch[i].delay    = 1u;
    g_ch[i].note_len = 1u; /* KT2 default length */
    g_ch[i].pos      = g_stream_start[i];
  }

  g_playing = true;
}

/* =========================================================
 * Player interface: update
 *
 * Advances song playback by one tick.
 * Returns true while the song is still playing, false when
 * playback has ended.
 * ========================================================= */
bool update(void)
{
  if (!g_playing)
  {
    return false;
  }

  g_player_interface->memory_activate_segment(g_song_segment);
  sok_frame();

  if (!g_playing)
  {
    sok_mute_all();
  }
  return g_playing;
}

/* =========================================================
 * Support functions
 * ========================================================= */

static void sok_copy_trimmed_field(char *dst, const uint8_t *src, uint8_t len)
{
  int i;
  memcpy(dst, src, len);
  dst[len] = '\0';
  for (i = (int) len - 1; i >= 0 && (dst[i] == ' ' || dst[i] == '\0'); i--)
  {
    dst[i] = '\0';
  }
  if (dst[0] == '\0')
  {
    dst[0] = '-';
    dst[1] = '\0';
  }
}

static uint8_t sok_bank_byte(uint16_t off)
{
  if (off < SOK_BANK_SIZE)
  {
    return g_soksoft_bank[off];
  }
  off = (uint16_t) (off - SOK_BANK_SIZE);
  return (off < g_payload_len) ? SONG_BASE[off] : 0u;
}

static uint8_t sok_read_byte(void)
{
  if (g_c->pos < g_payload_len)
  {
    return SONG_BASE[g_c->pos++];
  }
  return 0u;
}

static void sok_mute_all(void)
{
  uint8_t reg;
  for (reg = 0x30u; reg <= 0x38u; reg++)
  {
    OPLL_WRITE(reg, 0xFFu);
  }
}

static void sok_silence(void)
{
  uint8_t reg;
  for (reg = 0x20u; reg <= 0x28u; reg++)
  {
    OPLL_WRITE(reg, 0x00u);
  }
  OPLL_WRITE(0x0Eu, 0x00u);
  sok_mute_all();
}

/* reset state of the player */
static void sok_reset_state(void)
{
  memset(g_ch, 0, sizeof(g_ch));
  g_active   = 0u;
  g_mute_req = 0u;
  g_mute     = 0u;
  g_fade_cnt = 0u;
  g_fade_vol = 0u;
  g_ctl      = 0u;
  g_vol_sd   = 0u;
  g_vol_hh   = 0u;
  g_vol_tom  = 0u;
  g_vol_cym  = 0u;
  g_tick_acc = 0u;
  memset(g_patch, 0, sizeof(g_patch));
  g_reg2   = 0u;
  g_reg3   = 0u;
  g_tempo  = SOK_DEFAULT_TEMPO;
  g_rhythm = 0x20u;
  memcpy(g_fnum, g_fnum_table, sizeof(g_fnum));
}

/* ---------------------------- OPLL output --------------------------- */

/* write channel volume (attenuation 0..15) */
static void sok_write_volume(uint8_t v)
{
  if (g_ctl & 0x80u)
  {
    v = (uint8_t) (v + g_fade_vol);
    if (v >= 0x0Fu)
    {
      v = 0x0Fu;
    }
  }
  if (g_mute != 0u)
  {
    return;
  }

  if (g_cur >= 9u)
  {
    if (g_cur == 9u)
    {
      g_vol_tom = v;
      OPLL_WRITE(0x38u, (uint8_t) ((v << 4) | g_vol_cym));
    }
    else
    {
      g_vol_cym = v;
      OPLL_WRITE(0x38u, (uint8_t) ((g_vol_tom << 4) | v));
    }
  }
  else if (g_cur >= 7u)
  {
    if (g_cur == 7u)
    {
      g_vol_sd = v;
      OPLL_WRITE(0x37u, (uint8_t) ((g_vol_hh << 4) | v));
    }
    else
    {
      g_vol_hh = v;
      OPLL_WRITE(0x37u, (uint8_t) ((v << 4) | g_vol_sd));
    }
  }
  else
  {
    OPLL_WRITE((uint8_t) (0x30u + g_cur), (uint8_t) ((g_c->instrument << 4) | v));
  }
}

/* write F-number low / block+hi (rhythm channels share FM 6..8) */
static void sok_write_freq_raw(uint8_t l, uint8_t h)
{
  uint8_t ch = g_cur;
  if (ch >= 7u)
  {
    ch = (ch < 9u) ? 7u : 8u;
  }
  OPLL_WRITE((uint8_t) (0x10u + ch), l);
  OPLL_WRITE((uint8_t) (0x20u + ch), (uint8_t) ((g_c->flags & 0x10u) | h));
}

/* write F-number */
static void sok_write_freq(void)
{
  sok_write_freq_raw(g_c->f_lo, (uint8_t) ((g_c->octave << 1) | g_c->f_hi));
}

/* key off */
static void sok_key_off(void)
{
  if (g_cur >= 6u)
  {
    g_rhythm &= (uint8_t) ~g_rhythm_bit[g_cur - 6u];
    OPLL_WRITE(0x0Eu, g_rhythm);
  }
  else
  {
    OPLL_WRITE((uint8_t) (0x20u + g_cur), (uint8_t) ((g_c->octave << 1) | (g_c->flags & 0x20u)));
    g_c->flags &= 0xEFu;
  }
}

/* ------------------------------ LFO -------------------------------- */

/* true when 'h' has run past the limit in lfo_step's direction */
static bool sok_lfo_over(uint8_t h)
{
  uint8_t lim = g_c->lfo_step;
  if (lim & 0x80u)
  {
    return ((h & 0x80u) != 0u) && (h < lim);
  }
  return ((h & 0x80u) == 0u) && (h > lim);
}

/* apply new LFO output value */
static void sok_lfo_apply(uint8_t a)
{
  sok_ch_t *c = g_c;
  uint16_t  sum;
  uint8_t   lo, hi;

  c->lfo_out = a;
  if (!(c->lfo_ctl & 0x08u))
  {
    a = (uint8_t) (a + c->attn);
    if (a < 0x80u)
    {
      sok_write_volume(a);
    }
    return;
  }

  sum = (uint16_t) c->f_lo + a;
  lo  = (uint8_t) sum;
  hi  = (uint8_t) (c->f_hi + ((a & 0x80u) ? 0xFFu : 0x00u) + (uint8_t) (sum >> 8));
  hi |= (uint8_t) (c->octave << 1);
  sok_write_freq_raw(lo, hi);
}

/* (re)initialise LFO state */
static void sok_lfo_init(void)
{
  sok_ch_t *c = g_c;
  uint8_t   a;
  uint16_t  rate;

  if ((c->lfo_ctl & 0x03u) == 1u)
  {
    a = c->lfo_step;
    if (a & 0x80u)
    {
      if (!(c->lfo_ctl & 0x10u))
      {
        a           = (uint8_t) (0u - a);
        c->lfo_step = a;
      }
    }
    else if (c->lfo_ctl & 0x10u)
    {
      a           = (uint8_t) (0u - a);
      c->lfo_step = a;
    }
    c->lfo_out    = a;
    c->lfo_acc_lo = c->lfo_rate_lo;
    c->lfo_acc_hi = c->lfo_rate_hi;
    return;
  }

  c->lfo_acc_lo = 0u;
  c->lfo_acc_hi = 0u;
  c->lfo_out    = 0u;
  rate          = (uint16_t) c->lfo_rate_lo | ((uint16_t) c->lfo_rate_hi << 8);
  if (c->lfo_ctl & 0x10u)
  {
    if (!(c->lfo_step & 0x80u))
    {
      c->lfo_step = (uint8_t) (0u - c->lfo_step);
    }
    if (!(c->lfo_rate_hi & 0x80u))
    {
      rate = (uint16_t) (0u - rate);
    }
  }
  else
  {
    if (c->lfo_step & 0x80u)
    {
      c->lfo_step = (uint8_t) (0u - c->lfo_step);
    }
    if (c->lfo_rate_hi & 0x80u)
    {
      rate = (uint16_t) (0u - rate);
    }
  }
  c->lfo_rate_lo = (uint8_t) rate;
  c->lfo_rate_hi = (uint8_t) (rate >> 8);
}

/* per-tick LFO */
static void sok_lfo_tick(void)
{
  sok_ch_t *c = g_c;
  uint16_t  acc, rate;
  uint8_t   h;

  if (!(c->lfo_ctl & 0x80u))
  {
    return;
  }
  if (c->lfo_ctl & 0x40u)
  {
    c->lfo_acc_lo--;
    if (c->lfo_acc_lo != 0u)
    {
      return;
    }
    sok_lfo_init();
    c->lfo_ctl &= 0xBFu;
  }

  acc  = (uint16_t) c->lfo_acc_lo | ((uint16_t) c->lfo_acc_hi << 8);
  rate = (uint16_t) c->lfo_rate_lo | ((uint16_t) c->lfo_rate_hi << 8);

  switch (c->lfo_ctl & 0x03u)
  {
  case 0u: /* sawtooth */
    acc = (uint16_t) (acc + rate);
    h   = (uint8_t) (acc >> 8);
    if (sok_lfo_over(h))
    {
      h   = (uint8_t) (0u - c->lfo_step);
      acc = (uint16_t) ((uint16_t) h << 8);
    }
    if (h != c->lfo_out)
    {
      sok_lfo_apply(h);
    }
    break;

  case 1u: /* square */
    acc--;
    if (acc == 0u)
    {
      c->lfo_step = (uint8_t) (0u - c->lfo_step);
      sok_lfo_apply(c->lfo_step);
      acc = rate;
    }
    break;

  default: /* triangle */
    acc = (uint16_t) (acc + rate);
    h   = (uint8_t) (acc >> 8);
    if (sok_lfo_over(h))
    {
      c->lfo_step    = (uint8_t) (0u - c->lfo_step);
      rate           = (uint16_t) (0u - rate);
      c->lfo_rate_lo = (uint8_t) rate;
      c->lfo_rate_hi = (uint8_t) (rate >> 8);
    }
    if (h != c->lfo_out)
    {
      sok_lfo_apply(h);
    }
    break;
  }

  c->lfo_acc_lo = (uint8_t) acc;
  c->lfo_acc_hi = (uint8_t) (acc >> 8);
}

/* per-tick key on */
static void sok_key_on(void)
{
  sok_ch_t *c = g_c;

  if (g_mute != 0u)
  {
    return;
  }

  if (g_cur >= 6u)
  {
    g_rhythm |= g_rhythm_bit[g_cur - 6u];
    OPLL_WRITE(0x0Eu, g_rhythm);
    return;
  }

  OPLL_WRITE((uint8_t) (0x10u + g_cur), c->f_lo);
  OPLL_WRITE((uint8_t) (0x20u + g_cur), (uint8_t) ((c->octave << 1) | c->f_hi | 0x10u));
  c->flags |= 0x10u;

  if (!(c->lfo_ctl & 0x80u))
  {
    return;
  }
  if (c->lfo_delay != 0u)
  {
    c->lfo_acc_lo = c->lfo_delay;
    c->lfo_ctl |= 0x40u;
    return;
  }
  if (c->lfo_ctl & 0x04u)
  {
    sok_lfo_init();
  }
  sok_lfo_apply(c->lfo_out);
}

/* ---------------------------- commands ----------------------------- */

/* gate length = note_len * (flags & 7) / 8 */
static void sok_calc_gate(void)
{
  uint16_t p = (uint16_t) ((uint16_t) g_c->note_len << 5);
  p          = (uint16_t) (p * (uint16_t) (g_c->flags & 0x07u));
  g_c->gate  = (uint8_t) (p >> 8);
}

static void sok_set_volume(uint8_t v)
{
  g_c->volume   = v;
  g_c->venv_rld = 0u;
  g_c->venv_cnt = 0u;
  g_c->attn     = (uint8_t) (0x0Fu - v);
}

/* instrument select / custom patch upload */
static void sok_set_instrument(uint8_t a)
{
  uint16_t base;
  uint8_t  i;

  if (a < 0x10u)
  {
    g_c->instrument = a;
    return;
  }
  g_c->instrument = 0u;
  a               = (uint8_t) (a - 0x10u);
  base            = (uint16_t) (SOK_BANK_PATCH_OFFSET + ((uint16_t) a << 3));
  for (i = 0u; i < 8u; i++)
  {
    g_patch[i] = sok_bank_byte((uint16_t) (base + i));
    OPLL_WRITE(i, g_patch[i]);
  }
  g_reg2 = g_patch[2];
  g_reg3 = g_patch[3];
}

/* push loop frame */
static void sok_loop_push(uint8_t count)
{
  sok_ch_t *c = g_c;
  memmove(&c->loop_stk[3], &c->loop_stk[0], 12u);
  c->loop_stk[0] = count;
  c->loop_stk[1] = (uint8_t) c->pos;
  c->loop_stk[2] = (uint8_t) (c->pos >> 8);
}

/* loop end */
static void sok_loop_end(void)
{
  sok_ch_t *c = g_c;
  uint8_t   n = c->loop_stk[0];

  if (n != 0u)
  {
    n--;
    if (n == 0u)
    {
      memmove(&c->loop_stk[0], &c->loop_stk[3], 12u);
      return;
    }
    c->loop_stk[0] = n;
  }
  c->pos = (uint16_t) c->loop_stk[1] | ((uint16_t) c->loop_stk[2] << 8);
}

/* REPSTELSTEMMINGIN (KT2 only, "NS" command): rebuild the F-number table */
static void sok_set_tuning(uint8_t n)
{
  uint8_t i;
  if (n >= SOK_TUNING_COUNT)
  {
    return;
  }
  for (i = 0u; i < 12u; i++)
  {
    uint16_t centre     = (uint16_t) (g_tuning_perfect[i] + (int16_t) g_tuning_rows[n][i]);
    g_fnum[i * 3u]      = (uint16_t) (centre + (int16_t) g_tuning_fine[i * 2u]);
    g_fnum[i * 3u + 1u] = centre;
    g_fnum[i * 3u + 2u] = (uint16_t) (centre + (int16_t) g_tuning_fine[i * 2u + 1u]);
  }
}

/* extended commands */
static void sok_op_ext(uint8_t sub)
{
  sok_ch_t *c = g_c;
  uint8_t   v, t;

  switch (sub)
  {
  case 0u:
    c->flags |= 0x40u;
    break;
  case 1u:
    c->flags &= 0x37u;
    sok_key_off();
    break;
  case 2u:
    c->flags &= 0xDFu;
    break;
  case 3u:
    c->flags |= 0x20u;
    break;
  case 4u:
    g_reg2 = g_patch[2];
    OPLL_WRITE(2u, g_reg2);
    break;
  case 5u:
    g_reg2 = (uint8_t) ((g_reg2 & 0xC0u) | (((g_reg2 & 0x3Fu) - 1u) & 0x3Fu));
    OPLL_WRITE(2u, g_reg2);
    break;
  case 6u:
    g_reg2 = (uint8_t) ((g_reg2 & 0xC0u) | (((g_reg2 & 0x3Fu) + 1u) & 0x3Fu));
    OPLL_WRITE(2u, g_reg2);
    break;
  case 7u:
    g_reg3 = (uint8_t) ((g_reg3 & 0xF8u) | (g_patch[3] & 0x07u));
    OPLL_WRITE(3u, g_reg3);
    break;
  case 8u:
    g_tempo = sok_read_byte();
    break;
  case 9u:
    c->lfo_delay = sok_read_byte();
    break;
  case 10u:
    g_reg3 = (uint8_t) ((g_reg3 & 0xE7u) | (g_patch[3] & 0x18u));
    OPLL_WRITE(3u, g_reg3);
    break;
  case 11u:
    v      = sok_read_byte();
    g_reg2 = (uint8_t) ((g_patch[2] & 0xC0u) | (v ^ 0x3Fu));
    OPLL_WRITE(2u, g_reg2);
    break;
  case 12u:
    v      = sok_read_byte();
    g_reg3 = (uint8_t) ((g_reg3 & 0xF8u) | v);
    OPLL_WRITE(3u, g_reg3);
    break;
  case 13u:
    v = sok_read_byte();
    t = (uint8_t) (v >> 1);
    if (v & 1u)
    {
      t |= 0x02u;
    }
    g_reg3 = (uint8_t) ((g_reg3 & 0xE7u) | (uint8_t) (t << 3));
    OPLL_WRITE(3u, g_reg3);
    break;
  case 14u:
    sok_set_tuning(sok_read_byte());
    break; /* KT2: NSxx  */
  case 15u:
    (void) sok_read_byte();
    break; /* KT2: chip select (OPLL only here) */
  default:
    break;
  }
}

/* Returns true when the channel is done for this tick (handler did 'pop hl'). */
static bool sok_dispatch(uint8_t acc)
{
  sok_ch_t *c = g_c;
  uint8_t   i, v, t;
  uint16_t  off;

  for (i = 0u; i < SOK_NUM_CMD_CLASSES; i++)
  {
    if (acc < g_cmd_thr[i])
    {
      break;
    }
    acc = (uint8_t) (acc - g_cmd_thr[i]);
  }

  switch (i)
  {
  case 0u: /* note (acc = 0..35) */
  {
    uint16_t fn;
    c->note = acc;
    fn      = g_fnum[acc % SOK_FNUM_TABLE_COUNT];
    c->f_lo = (uint8_t) fn;
    c->f_hi = (uint8_t) (fn >> 8);
    sok_write_freq();
    sok_write_volume(c->attn);
    if (c->flags < 0x80u)
    {
      t = (uint8_t) (c->flags + 0x40u);
      if (t & 0x80u)
      {
        c->flags = t;
      }
      sok_key_off();
      sok_key_on();
    }
    c->delay = c->note_len;
    return true;
  }

  case 1u: /* rest */
    c->x0c = 0u;
    sok_key_off();
    c->delay = c->note_len;
    t        = (uint8_t) (c->flags + 0x40u);
    if (t & 0x80u)
    {
      c->flags = (uint8_t) (t & 0x7Fu);
    }
    return true;

  case 2u: /* octave -1 / +1 */
    c->octave = (uint8_t) ((c->octave + (acc ? 1u : 0xFFu)) & 0x07u);
    return false;

  case 3u: /* octave absolute */
    c->octave = acc;
    return false;

  case 4u: /* volume -1 / +1 */
    sok_set_volume((uint8_t) ((c->volume + (acc ? 1u : 0xFFu)) & 0x0Fu));
    return false;

  case 5u: /* volume absolute */
    sok_set_volume(acc);
    return false;

  case 6u: /* instrument 0..31 */
    sok_set_instrument(acc);
    return false;

  case 7u: /* loop start, count 0..15 */
    sok_loop_push(acc);
    return false;

  case 8u: /* loop end */
    sok_loop_end();
    return false;

  case 9u: /* volume envelope */
    off           = (uint16_t) (SOK_BANK_VENV_OFFSET + (uint16_t) acc * 3u);
    c->venv_cnt   = sok_bank_byte(off);
    c->venv_rld   = c->venv_cnt;
    c->venv_tgt   = sok_bank_byte((uint16_t) (off + 1u));
    c->venv_step  = sok_bank_byte((uint16_t) (off + 2u));
    c->venv_start = c->attn;
    return false;

  case 10u: /* pitch slide */
    off           = (uint16_t) (SOK_BANK_PSLIDE_OFFSET + (uint16_t) acc * 3u);
    c->pslide_cnt = sok_bank_byte(off);
    c->pslide_rld = c->pslide_cnt;
    c->pslide_lo  = sok_bank_byte((uint16_t) (off + 1u));
    c->pslide_hi  = sok_bank_byte((uint16_t) (off + 2u));
    return false;

  case 11u: /* falls through into the 8A39 code in the original,   */
  case 14u: /* so both read the next byte as the note length       */
    c->note_len = sok_read_byte();
    sok_calc_gate();
    return false;

  case 12u: /* note length = acc */
    c->note_len = acc;
    sok_calc_gate();
    return false;

  case 13u: /* gate fraction */
    c->flags = (uint8_t) ((c->flags & 0xF0u) | acc);
    sok_calc_gate();
    return false;

  case 15u: /* loop start, count byte */
    sok_loop_push(sok_read_byte());
    return false;

  case 16u: /* instrument byte */
    sok_set_instrument(sok_read_byte());
    return false;

  case 17u: /* global fade / stop control */
    v          = sok_read_byte();
    g_ctl      = (uint8_t) (v | 0x80u);
    g_mute_req = (uint8_t) (v & 0x80u);
    if ((v & 0x40u) && g_fade_vol == 0u)
    {
      g_fade_vol = 0x10u; /* KT2: fade-in starts fully attenuated */
    }
    return false;

  case 18u: /* LFO (vibrato / tremolo) select */
    off            = (uint16_t) (SOK_BANK_LFO_OFFSET + ((uint16_t) sok_read_byte() << 2));
    c->lfo_ctl     = sok_bank_byte(off);
    c->lfo_step    = sok_bank_byte((uint16_t) (off + 1u));
    c->lfo_rate_lo = sok_bank_byte((uint16_t) (off + 2u));
    c->lfo_rate_hi = sok_bank_byte((uint16_t) (off + 3u));
    sok_lfo_init();
    return false;

  default: /* extended commands */
    sok_op_ext(sok_read_byte());
    return false;
  }
}

/* run commands until a note/rest ends this channel's step */
static void sok_run_stream(void)
{
  sok_ch_t *c     = g_c;
  uint8_t   guard = 0u;

  while (guard != 255u)
  {
    uint8_t op;

    guard++;
    if (c->pos >= g_payload_len)
    {
      sok_key_off();
      return;
    }
    op = SONG_BASE[c->pos];
    if (op == 0u)
    {
      sok_key_off();
      return;
    }
    c->pos++;
    if (sok_dispatch((uint8_t) (op - 1u)))
    {
      return;
    }
  }
}

/* one sequencer tick for one channel */
static void sok_step_channel(uint8_t n)
{
  sok_ch_t *c = &g_ch[n];

  g_c   = c;
  g_cur = n;
  c->x0c &= 0x7Fu;

  if (c->delay == 0u)
  {
    if (!c->done)
    {
      c->done = 1u;
      sok_key_off();
    }
    return;
  }

  g_active = 1u;
  sok_lfo_tick();
  c->delay--;

  if (!(c->flags & 0x80u) && c->gate == c->delay)
  {
    sok_key_off();
  }

  if (c->delay != 0u)
  {
    bool applied = false;

    if (c->venv_cnt != 0u)
    {
      c->venv_cnt--;
      if (c->venv_cnt == 0u)
      {
        uint16_t s = (uint16_t) c->venv_step + c->volume;
        uint8_t  r = (uint8_t) s;
        bool     apply;

        if (s > 0xFFu)
        {
          apply = (r >= c->venv_tgt);
        }
        else
        {
          apply = (r <= c->venv_tgt);
        }
        if (apply)
        {
          c->volume = r;
          c->attn   = (uint8_t) (r ^ 0x0Fu);
          sok_write_volume(c->attn);
          c->venv_cnt = c->venv_rld;
          applied     = true;
        }
      }
    }
    if (!applied && (g_ctl & 0x80u))
    {
      sok_write_volume(c->attn);
    }

    if (c->pslide_cnt == 0u)
    {
      return;
    }
    c->pslide_cnt--;
    if (c->pslide_cnt != 0u)
    {
      return;
    }
    c->pslide_cnt = c->pslide_rld;
    {
      uint16_t f = (uint16_t) c->f_lo | ((uint16_t) c->f_hi << 8);
      f          = (uint16_t) (f + ((uint16_t) c->pslide_lo | ((uint16_t) c->pslide_hi << 8)));
      c->f_lo    = (uint8_t) f;
      c->f_hi    = (uint8_t) (f >> 8);
    }
    sok_write_freq();
    return;
  }

  /* delay expired, fetch next commands */
  c->pslide_cnt = 0u;
  if (c->venv_rld != 0u)
  {
    c->venv_cnt = c->venv_rld;
    c->attn     = c->venv_start;
    c->volume   = (uint8_t) (c->attn ^ 0x0Fu);
  }
  sok_run_stream();
}

/* fade/stop control + tempo accumulator */
static void sok_frame(void)
{
  uint8_t  a = g_ctl;
  uint16_t t;
  uint8_t  acc;
  bool     force;
  uint8_t  i;

  if (a & 0x40u)
  {
    if ((a & 0x3Fu) <= g_fade_cnt)
    {
      g_fade_cnt = 0u;
      g_fade_vol--;
      if (g_fade_vol == 0u)
      {
        g_ctl = 0u;
      }
    }
    else
    {
      g_fade_cnt++;
    }
  }
  else if (a >= 0x80u)
  {
    if ((a & 0x3Fu) <= g_fade_cnt)
    {
      g_fade_cnt = 0u;
      g_fade_vol++;
      if (g_fade_vol >= 0x10u)
      {
        if (g_mute_req != 0u)
        {
          g_mute = g_mute_req;
          g_ctl  = 0u;
          sok_mute_all();
        }
        else
        {
          sok_reset_state();
          sok_mute_all();
          g_playing = false;
          return;
        }
      }
    }
    else
    {
      g_fade_cnt++;
    }
  }

  g_active = 0x80u;
  t        = (uint16_t) ((uint16_t) g_tick_acc + g_tempo);
  acc      = (uint8_t) t;
  force    = (t > 0xFFu);

  for (;;)
  {
    if (!force && acc < SOK_TICK_THRESHOLD)
    {
      break;
    }
    force = false;
    acc   = (uint8_t) (acc - SOK_TICK_THRESHOLD);

    g_active = 0u;
    for (i = 0u; i < SOK_MAX_STREAMS; i++)
    {
      sok_step_channel(i);
    }
  }
  g_tick_acc = acc;

  if (g_active == 0u)
  {
    g_playing = false;
  }
}
