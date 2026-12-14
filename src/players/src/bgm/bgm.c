/*
 * MuSICA / BGM player implementation for RoboPlay
 */

#include <string.h>

#include "player_interface.h"
#include "bgm.h"

/* =========================================================
 * RoboPlay player interface
 * ========================================================= */

/* =========================================================
 * Player interface: get_player_info
 *
 * Return a short string identifying this player implementation.
 * ========================================================= */
const char* get_player_info(void)
{
  return "MuSICA / BGM Player v1.0 (OPLL+PSG+SCC) by RoboSoft";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
const char* get_song_title(void)
{
  return "-";
}

/* =========================================================
 * Player interface: get_song_author
 *
 * Return the author of the currently loaded song.
 * ========================================================= */
const char* get_song_author(void)
{
  return "-";
}

/* =========================================================
 * Player interface: get_song_description
 *
 * Get additional description of currently loaded song
 * ========================================================= */
const char* get_song_description(void)
{
  if (g_legacy)
    return "MuSICA BGM, old layout (FM only)";
  if (g_header.mode == 0)
    return "MuSICA BGM, new layout (6 melody + rhythm)";
  return "MuSICA BGM, new layout (9 melody)";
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
  return 0;
}

/* =========================================================
 * Player interface: get_refresh_rate
 *
 * Returns the playback refresh rate required by this player in Hz.
 * ========================================================= */
float get_refresh_rate(void)
{
  /* MuSICA runs from the VDP interrupt; software envelopes are specified in 1/60 s */
  return 60.0f;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified BGM file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char* const file_name)
{
  uint16_t n, offset, base = 0;
  bool have_base;
  uint8_t i;

  g_player_interface->file_open(file_name);

  g_segment = g_player_interface->memory_get_initial_segment();
  g_player_interface->memory_activate_segment(g_segment);

  /* A MuSICA .BGM is a BSAVE file: skip FEh,start,end,exec and use
     'start' as the base for the absolute addresses inside the data. */
  n = g_player_interface->file_read_to_segment(0, BSAVE_HEADER_SIZE);
  if (n < BSAVE_HEADER_SIZE)
  {
    g_player_interface->file_close();
    return false;
  }
  if (SONG_BASE[0] == BSAVE_MAGIC)
  {
    base = read16(SONG_BASE + 1);
    have_base = true;
    offset = 0;                /* data starts at the next file byte */
  } else{
    have_base = false;
    offset = BSAVE_HEADER_SIZE;        /* raw data: keep the 7 bytes already read */
  }

  /* Song data lives below the driver (A000h..CDFFh) so one segment is plenty. */
  while (offset < SONG_DATA_SIZE)
  {
    n = g_player_interface->file_read_to_segment(offset, (uint16_t)(SONG_DATA_SIZE - offset));
    if (n == 0) break;
    offset += n;
  }
  g_player_interface->file_close();

  if (offset < MUSICA_HEADER_SIZE || offset >= SONG_DATA_SIZE)
    return false;
  g_song_size = offset;

  g_legacy = false;
  if (SONG_BASE[0] <= 1)
  {
    /* current layout: mode byte, 17 pointers to sequence lists */
    g_header.mode = SONG_BASE[0];
    for (i = 0; i < MUSICA_MAX_CHANNELS; i++)
      g_header.seq_ptr[i] = read16(SONG_BASE + 1 + i * 2);

    /* mode 0: channel 7 = rhythm, channels 8 and 9 unused */
    if (g_header.mode == 0)
    {
      g_header.seq_ptr[7] = 0;
      g_header.seq_ptr[8] = 0;
    }
    g_base_addr = have_base ? base : guess_base();
  }
  else if (have_base && read_legacy_header(base))
  {
    g_legacy = true;
    g_base_addr = base;
  }
  else
  {
    return false;                /* not a layout we know: stay silent on purpose */
  }

  g_use_opll = g_use_psg = g_use_scc = false;
  for (i = 0; i < MUSICA_MAX_CHANNELS; i++)
  {
    if (!g_header.seq_ptr[i]) continue;
    if (i <= CH_OPLL_END)    g_use_opll = true;
    else if (i <= CH_PSG_END)  g_use_psg  = true;
    else             g_use_scc  = true;
  }
  if (g_use_opll) g_player_interface->use_audio_type(AUDIO_TYPE_OPLL);
  if (g_use_psg)  g_player_interface->use_audio_type(AUDIO_TYPE_PSG);
  if (g_use_scc)  g_player_interface->use_audio_type(AUDIO_TYPE_SCC);

  return true;
}

/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(const uint8_t subsong)
{
  uint8_t i;
  uint16_t off;
  MUSICA_CH *c;

  (void)subsong;

  g_player_interface->memory_activate_segment(g_segment);
  memset(g_ch, 0, sizeof(g_ch));
  memset(g_rhythm_vol, 0, sizeof(g_rhythm_vol));    /* 0 = loudest */

  silence_all();

  if (g_use_opll)
  {
    for (i = 0; i < 9; i++)
    {
      if (g_header.mode == 0 && i >= CH_RHYTHM) break;
      OPLL_WRITE(0x30 + i, 0xA0);        /* default timbre 7Ah, volume 60h */
    }
    if (g_header.mode == 0)
    {
      /* rhythm mode on + fixed rhythm frequencies */
      OPLL_WRITE(0x16, 0x20); OPLL_WRITE(0x26, 0x05);
      OPLL_WRITE(0x17, 0x50); OPLL_WRITE(0x27, 0x05);
      OPLL_WRITE(0x18, 0xC0); OPLL_WRITE(0x28, 0x01);
      OPLL_WRITE(0x36, 0x00); OPLL_WRITE(0x37, 0x00); OPLL_WRITE(0x38, 0x00);
      OPLL_WRITE(0x0E, 0x20);
    }
  }
  if (g_use_psg)
  {
    g_psg_mixer = 0xBF;              /* all tone + noise off; bit 7 set as the MSX BIOS does */
    PSG_1_WRITE(7, g_psg_mixer);
  }
  if (g_use_scc)
  {
    for (i = 0; i < 5; i++)
      g_player_interface->set_scc_waveform(i, default_scc_wave);
  }

  for (i = 0; i < MUSICA_MAX_CHANNELS; i++)
  {
    c = &g_ch[i];

    /* defaults from the spec */
    c->volume  = (i <= CH_OPLL_END) ? 0 : 15;  /* ASSUMPTION for PSG/SCC: audible */
    c->timbre  = 0x0A;               /* 7Ah */
    c->q     = 8;
    c->lfo_speed = 1;
    c->out_cache = 0xFF;
    c->tim_at  = 0x1F;               /* ASSUMPTION: instant on / off */
    c->tim_dt  = 0x1F;
    c->tim_sl  = 15;
    c->tim_rt  = 0x1F;
    c->tim_tn  = 0x08;               /* tone on, noise off */

    if (!g_header.seq_ptr[i] || !rel(g_header.seq_ptr[i], &off))
      continue;
    if (g_legacy)
    {              /* the pointer is the command stream itself */
      c->pos      = off;
      c->block_start  = off;
      c->repeats_left = 1;
      c->active     = true;
    } 
    else
    {
      c->seq_pos = off;
      c->active  = next_block(c);
    }
  }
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
  bool any_active = false;
  uint8_t i;

  for (i = 0; i < MUSICA_MAX_CHANNELS; i++)
  {
    if (!g_ch[i].active) continue;
    any_active = true;
    process_channel(i);
  }
  return any_active;
}
/* =========================================================
 * Small helpers
 * ========================================================= */

static uint16_t read16(const uint8_t *p)
{
  return (uint16_t)(p[0] | (p[1] << 8));
}

static bool is_rhythm(uint8_t ch)
{
  return g_header.mode == 0 && ch == CH_RHYTHM;
}

/* absolute address in the file -> offset in the loaded data */
static bool rel(uint16_t abs_addr, uint16_t *off)
{
  if (abs_addr < g_base_addr) return false;
  abs_addr -= g_base_addr;
  if (abs_addr >= g_song_size) return false;
  *off = abs_addr;
  return true;
}

static const uint8_t *song_ptr(uint16_t abs_addr, uint16_t need)
{
  uint16_t off;
  if (!rel(abs_addr, &off)) return 0;
  if ((uint16_t)(g_song_size - off) < need) return 0;
  return SONG_BASE + off;
}

/* Note length / wait format: bytes are summed while the byte just read is FFh */
static uint16_t read_len(const uint8_t **pp)
{
  const uint8_t *p = *pp;
  uint16_t len = 0;
  uint8_t b;
  do
  {
    b = *p++;
    len += b;
  } while (b == 0xFF);
  *pp = p;
  return len;
}

/* =========================================================
 * Chip helpers
 * ========================================================= */

static void opll_set_voice(uint8_t ch, const MUSICA_CH *c)
{
  /* FM volume: 60h = loudest = attenuation 0, so it is written as is */
  OPLL_WRITE(0x30 + ch, (uint8_t)((c->timbre << 4) | (c->volume & 0x0F)));
}

static void opll_write_20(uint8_t ch, MUSICA_CH *c)
{
  OPLL_WRITE(0x20 + ch, c->reg20);
}

static void key_off(uint8_t ch)
{
  MUSICA_CH *c = &g_ch[ch];

  if (is_rhythm(ch)) return;
  c->key_on = false;
  if (ch <= CH_OPLL_END)
  {
    if (c->reg20 & 0x10)
    {
      c->reg20 &= (uint8_t)~0x10;  /* keep block/fnum: no pitch jump in release */
      opll_write_20(ch, c);
    }
  } 
  else if (c->env_phase != ENV_IDLE)
  {
    c->env_phase = ENV_RELEASE;
    c->env_cnt = 0;
  }
}

static void silence_channel(uint8_t ch)
{
  MUSICA_CH *c = &g_ch[ch];

  if (is_rhythm(ch))
  {
    OPLL_WRITE(0x0E, 0x20);
  } 
  else if (ch <= CH_OPLL_END)
  {
    key_off(ch);
  }
  else
  {
    c->key_on = false;
    c->env_phase = ENV_IDLE;
    c->env_level = 0;
    c->out_cache = 0;
    if (ch <= CH_PSG_END)
      PSG_1_WRITE(8 + (ch - CH_PSG_START), 0);
    else
      g_player_interface->set_scc_volume(ch - CH_SCC_START, 0);
  }
}

static void end_channel(uint8_t ch)
{
  g_ch[ch].active = false;
  silence_channel(ch);
}

static void silence_all(void)
{
  uint8_t ch;

  if (g_use_opll)
  {
    OPLL_WRITE(0x0E, 0x00);
    for (ch = 0; ch < 9; ch++)
    {
      OPLL_WRITE(0x20 + ch, 0x00);
      OPLL_WRITE(0x30 + ch, 0x0F);
    }
  }
  if (g_use_psg)
  {
    PSG_1_WRITE(8, 0);
    PSG_1_WRITE(9, 0);
    PSG_1_WRITE(10, 0);
  }
  if (g_use_scc)
  {
    for (ch = 0; ch < 5; ch++)
      g_player_interface->set_scc_volume(ch, 0);
  }
}

/* PSG mixer: timbre byte bit0 = tone off, bit3 = noise off (set = off).
   Shift them to this channel's bits of register 7. */
static void psg_apply_mixer(uint8_t p, const MUSICA_CH *c)
{
  uint8_t m = g_psg_mixer;

  m &= (uint8_t)~((1 << p) | (8 << p));
  if (c->tim_tn & 0x01) m |= (uint8_t)(1 << p);
  if (c->tim_tn & 0x08) m |= (uint8_t)(8 << p);
  g_psg_mixer = m;
  PSG_1_WRITE(7, m);
  PSG_1_WRITE(6, c->tim_nf & 0x1F);
}

/* =========================================================
 * Software envelope (PSG / SCC)
 *
 * Attack / decay / release byte: high nibble = frames per step,
 * low nibble = level change per step.  Sustain = level 0..15.
 * ========================================================= */

static void env_start(MUSICA_CH *c)
{
  c->env_phase = ENV_ATTACK;
  c->env_level = 0;
  c->env_cnt = 0;
}

static uint8_t env_step(uint8_t param, uint8_t *cnt)
{
  uint8_t period = param >> 4;

  if (period == 0) period = 1;
  if (++*cnt < period) return 0;
  *cnt = 0;
  return param & 0x0F;
}

static void env_tick(uint8_t ch)
{
  MUSICA_CH *c = &g_ch[ch];
  uint8_t step, out;

  switch (c->env_phase)
  {
  case ENV_ATTACK:
    step = env_step(c->tim_at, &c->env_cnt);
    if (step)
    {
      c->env_level += step;
      if (c->env_level >= 15)
      {
        c->env_level = 15;
        c->env_phase = ENV_DECAY;
        c->env_cnt = 0;
      }
    }
    break;
  case ENV_DECAY:
    if (c->env_level <= c->tim_sl)
    {
      c->env_phase = ENV_SUSTAIN;
      break;
    }
    step = env_step(c->tim_dt, &c->env_cnt);
    if (step){
      if ((uint8_t)(c->env_level - c->tim_sl) <= step)
      {
        c->env_level = c->tim_sl;
        c->env_phase = ENV_SUSTAIN;
      } else
      {
        c->env_level -= step;
      }
    }
    break;
  case ENV_RELEASE:
    step = env_step(c->tim_rt, &c->env_cnt);
    if (step)
    {
      if (c->env_level <= step)
      {
        c->env_level = 0;
        c->env_phase = ENV_IDLE;
      } else
      {
        c->env_level -= step;
      }
    }
    break;
  default:                 /* idle / sustain */
    break;
  }

  /* ASSUMPTION: channel volume scales the envelope level */
  out = (uint8_t)(((uint16_t)c->env_level * c->volume + 7) / 15);
  if (out != c->out_cache)
  {
    c->out_cache = out;
    if (ch <= CH_PSG_END)
      PSG_1_WRITE(8 + (ch - CH_PSG_START), out);
    else
      g_player_interface->set_scc_volume(ch - CH_SCC_START, out);
  }
}

/* =========================================================
 * Timbres (command 83h)
 * ========================================================= */

static void fm_load_user_timbre(const MUSICA_CH *c)
{
  const uint8_t *t;
  uint8_t i;

  if (!c->utim_abs) return;
  t = song_ptr(c->utim_abs, 8);
  if (!t) return;
  for (i = 0; i < 8; i++)
    OPLL_WRITE(i, t[i]);
}

static void apply_user_timbre(uint8_t ch, uint16_t abs_addr)
{
  MUSICA_CH *c = &g_ch[ch];
  const uint8_t *t;

  if (ch <= CH_OPLL_END)
  {
    c->utim_abs = abs_addr;
    c->timbre = 0;               /* ASSUMPTION: 83h also selects the user instrument */
    fm_load_user_timbre(c);
    opll_set_voice(ch, c);
  } else if (ch <= CH_PSG_END)
  {
    /* AT, DT, SL, RT, noise freq, tone/noise bits.  Real files store these
       records padded to 8 bytes (two trailing zero bytes), 6 are used. */
    t = song_ptr(abs_addr, 6);
    if (!t) return;
    c->tim_at = t[0];
    c->tim_dt = t[1];
    c->tim_sl = t[2] & 0x0F;
    c->tim_rt = t[3];
    c->tim_nf = t[4];
    c->tim_tn = t[5];
    psg_apply_mixer(ch - CH_PSG_START, c);
  }
  else
  {
    t = song_ptr(abs_addr, 36);
    if (!t) return;
    c->tim_at = t[0];
    c->tim_dt = t[1];
    c->tim_sl = t[2] & 0x0F;
    c->tim_rt = t[3];
    memcpy(g_wave_tmp, t + 4, 32);       /* don't hand out a pointer into the song segment */
    g_player_interface->set_scc_waveform(ch - CH_SCC_START, g_wave_tmp);
  }
}

/* =========================================================
 * Notes
 * ========================================================= */

static int16_t pitch_total(const MUSICA_CH *c)
{
  int16_t t = (int16_t)(c->base_idx * 256) + c->lfo_off;

  t += (int16_t)c->detune * BGM_DETUNE_SCALE;  /* raises the pitch */
  if (t < 0) t = 0;
  if (t > PITCH_MAX) t = PITCH_MAX;
  return t;
}

static void opll_from_pitch(int16_t total, uint8_t *blk, uint16_t *fn)
{
  uint8_t  n  = (uint8_t)(total >> 8);
  uint8_t  frac = (uint8_t)(total & 0xFF);
  uint8_t  oct  = n / 12;
  uint8_t  semi = n % 12;
  uint16_t a = opll_fnum12[semi];
  uint16_t b = (semi == 11) ? (uint16_t)(opll_fnum12[0] << 1) : opll_fnum12[semi + 1];
  uint8_t  block = oct;              /* the table is one block below the octave's block */
  uint16_t f = a + (uint16_t)(((b - a) * (uint16_t)frac) >> 8);

  while (f > 511 && block < 7) { f = (f + 1) >> 1; block++; }
  if (f > 511) f = 511;
  *blk = block;
  *fn  = f;
}

static uint16_t period_from_pitch(int16_t total)
{
  uint8_t  n  = (uint8_t)(total >> 8);
  uint8_t  frac = (uint8_t)(total & 0xFF);
  uint16_t a = psg_period[n];
  uint16_t b = psg_period[(n < 95) ? n + 1 : n];

  return (uint16_t)(a - (uint16_t)(((uint16_t)(a - b) * (uint16_t)frac) >> 8));
}

static void apply_pitch(uint8_t ch, MUSICA_CH *c)
{
  int16_t t = pitch_total(c);

  if (ch <= CH_OPLL_END)
  {
    uint8_t  block;
    uint16_t fn;

    opll_from_pitch(t, &block, &fn);
    OPLL_WRITE(0x10 + ch, (uint8_t)(fn & 0xFF));
    c->reg20 = (uint8_t)((c->sustain ? 0x20 : 0) | (c->key_on ? 0x10 : 0) |
               (block << 1) | (fn >> 8));
    opll_write_20(ch, c);
  }
  else
  {
    uint16_t period = period_from_pitch(t);

    if (ch <= CH_PSG_END)
    {
      uint8_t p = ch - CH_PSG_START;
      PSG_1_WRITE(p * 2,   (uint8_t)(period & 0xFF));
      PSG_1_WRITE(p * 2 + 1, (uint8_t)(period >> 8));
    } else
    {
      /* SCC: f = 111861 / (period + 1), PSG: f = 111861 / period */
      g_player_interface->set_scc_frequency(ch - CH_SCC_START, period - 1);
    }
  }
}

static void note_on(uint8_t ch, MUSICA_CH *c, uint8_t note)
{
  uint8_t idx = note - 1;            /* 01h = O1C */
  uint8_t retrigger = !(c->legato && c->key_on);

  /* Portamento: start at the pitch that is sounding now (which is not the previous
     note's target when that glide was cut short) and glide to the new note. */
  if (c->porta)
  {
    int16_t cur = (int16_t)(c->base_idx * 256) + c->lfo_off;

    if (cur < 0) cur = 0;
    if (cur > PITCH_MAX) cur = PITCH_MAX;
    c->lfo_off = c->has_prev ? (int16_t)(cur - (int16_t)(idx * 256)) : 0;
  } else if (retrigger)
  {
    c->lfo_off = 0;
  }
  if (retrigger)
  {
    c->lfo_cnt = 0;
    c->vib_phase = 0;
  }
  c->base_idx = idx;
  c->has_prev = true;

  if (ch <= CH_OPLL_END)
  {
    if (retrigger && c->key_on)
    {        /* force a new attack */
      c->reg20 &= (uint8_t)~0x10;
      opll_write_20(ch, c);
    }
    if (retrigger && c->timbre == 0)
      fm_load_user_timbre(c);
    opll_set_voice(ch, c);
  }
  else if (retrigger)
  {
    if (ch <= CH_PSG_END)
      psg_apply_mixer(ch - CH_PSG_START, c);
    env_start(c);
  }
  c->key_on = true;
  apply_pitch(ch, c);              /* writes frequency (+ key-on for OPLL) */
}

/* current vibrato offset: triangle position * depth, in 1/256 semitone */
static int16_t vib_offset(const MUSICA_CH *c)
{
  return (int16_t)((int16_t)vib_tri[c->vib_phase] * (int16_t)c->vibrato / 3)
       * BGM_VIBRATO_SCALE;
}

static void lfo_tick(uint8_t ch)
{
  MUSICA_CH *c = &g_ch[ch];

  if (!c->key_on || (!c->porta && !c->vibrato)) return;
  if (++c->lfo_cnt < c->lfo_speed) return;
  c->lfo_cnt = 0;

  if (c->porta)
  {
    if (c->lfo_off == 0) return;
    if (c->lfo_off > 0)
    {
      c->lfo_off -= (int16_t)c->porta * BGM_PORTA_SCALE;
      if (c->lfo_off < 0) c->lfo_off = 0;
    }
    else
    {
      c->lfo_off += (int16_t)c->porta * BGM_PORTA_SCALE;
      if (c->lfo_off > 0) c->lfo_off = 0;
    }
  }
  else
  {
    c->vib_phase = (uint8_t)((c->vib_phase + 1) % VIB_STEPS);
    c->lfo_off = vib_offset(c);
  }
  apply_pitch(ch, c);
}

static void set_gate(MUSICA_CH *c, uint16_t len)
{
  uint16_t g;

  if (c->legato) { c->gate = 0; return; }    /* Q is ignored with legato */
  if (c->q == 0)
    g = len - 1;                 /* last count is always a break */
  else
    g = (uint16_t)(len * c->q) >> 3;       /* Q8 = full length */
  if (g == 0) g = 1;
  c->gate = (g >= len) ? 0 : g;
}

/* =========================================================
 * Command interpreter
 * ========================================================= */

/* Returns true when the command started a note / wait (= consumed time). */
static bool cmd_melody(uint8_t ch, MUSICA_CH *c, uint8_t cmd, const uint8_t **pp)
{
  const uint8_t *p = *pp;
  uint16_t len;
  uint8_t reg, val;

  if (cmd <= 0x5F)
  {               /* 00h rest, 01h..5Fh note */
    len = read_len(&p);
    if (len == 0) len = 1;           /* spec: 0 is not guaranteed */
    if (cmd == 0)
    {
      key_off(ch);
      c->gate = 0;
    }
    else
    {
      note_on(ch, c, cmd);
      set_gate(c, len);
    }
    c->note_length = len;
    *pp = p;
    return true;
  }

  if (cmd <= 0x6F)                    /* volume */
  {
    c->volume = cmd & 0x0F;
    if (ch <= CH_OPLL_END)
      opll_set_voice(ch, c);         /* PSG/SCC pick it up in env_tick() */
  }
  else if (cmd <= 0x7F)              /* FM timbre, ignored for PSG/SCC */
  {
    if (ch <= CH_OPLL_END)
    {
      c->timbre = cmd & 0x0F;
      opll_set_voice(ch, c);
    }
  }
  else
  {
    switch (cmd)
    {
    case 0x80:
    case 0x81:                 /* sustain off / on (FM only), no argument */
      if (ch <= CH_OPLL_END)
      {
        c->sustain = (cmd == 0x81);
        c->reg20 = (uint8_t)((c->reg20 & ~0x20) | (c->sustain ? 0x20 : 0));
        opll_write_20(ch, c);
      }
      break;
    case 0x82:
      p += BGM_CMD82_ARGS;
      break;
    case 0x83:
    {                 /* user timbre, 2 byte absolute address */
      uint16_t a = read16(p);
      p += 2;
      apply_user_timbre(ch, a);
      break;
    }
    case 0x84: c->legato = false; break;     /* no argument */
    case 0x85: c->legato = true;  break;
    case 0x86:
      c->q = *p++;
      if (c->q > 8) c->q = 8;
      break;
    case 0x87:                 /* detune */
      c->detune = *p++;
      if (c->key_on) apply_pitch(ch, c);
      break;
    case 0x88:                 /* portamento; excludes vibrato */
      c->porta = *p++;
      /* Switching portamento on must not disturb a glide that is still running
         (it is usually set between two notes); switching it off, or taking over
         from vibrato, clears the offset. */
      if (c->porta && c->vibrato)
      {
        c->vibrato = 0;
        c->lfo_off = 0;
      }
      else if (!c->porta)
      {
        c->lfo_off = 0;
      }
      if (c->key_on) apply_pitch(ch, c);
      break;
    case 0x89:                 /* vibrato; excludes portamento */
      c->vibrato = *p++;
      /* A depth change (songs fade the vibrato in with i0, i10, i20 ...) keeps the
         LFO phase and only rescales the offset; restarting the phase would make every
         step begin with a rising half cycle. */
      if (c->vibrato)
      {
        if (c->porta)
        {
          c->porta = 0;
          c->lfo_off = 0;
        }
        c->lfo_off = vib_offset(c);
      }
      else if (!c->porta)
      {
        c->lfo_off = 0;          /* vibrato switched off */
      }
      if (c->key_on) apply_pitch(ch, c);
      break;
    case 0x8A:
      p += BGM_CMD8A_ARGS;
      break;
    case 0x8B:                 /* LFO speed */
      c->lfo_speed = *p++;
      if (c->lfo_speed == 0) c->lfo_speed = 1;
      c->lfo_cnt = 0;
      break;
    case 0x8C:                 /* direct register write */
      reg = *p++;
      val = *p++;
      if (ch <= CH_OPLL_END)
        OPLL_WRITE(reg, val);
      else if (ch <= CH_PSG_END)
      {
        if (reg == 7) g_psg_mixer = val;
        PSG_1_WRITE(reg, val);
      } else
        SCC_WRITE(reg, val);
      break;
    case 0x8D:                 /* wait */
      len = read_len(&p);
      if (len == 0) len = 1;
      c->note_length = len;
      c->gate = 0;
      *pp = p;
      return true;
    default:                   /* 8Eh..FEh: unused */
      break;
    }
  }
  *pp = p;
  return false;
}

static void rhythm_volume(uint8_t mask, uint8_t v)
{
  if (mask & 0x10) g_rhythm_vol[0] = (uint8_t)((g_rhythm_vol[0] & 0xF0) | v);    /* BD  36h lo */
  if (mask & 0x01) g_rhythm_vol[1] = (uint8_t)((g_rhythm_vol[1] & 0x0F) | (v << 4)); /* HH  37h hi */
  if (mask & 0x08) g_rhythm_vol[1] = (uint8_t)((g_rhythm_vol[1] & 0xF0) | v);    /* SD  37h lo */
  if (mask & 0x04) g_rhythm_vol[2] = (uint8_t)((g_rhythm_vol[2] & 0x0F) | (v << 4)); /* TOM 38h hi */
  if (mask & 0x02) g_rhythm_vol[2] = (uint8_t)((g_rhythm_vol[2] & 0xF0) | v);    /* CYM 38h lo */
  OPLL_WRITE(0x36, g_rhythm_vol[0]);
  OPLL_WRITE(0x37, g_rhythm_vol[1]);
  OPLL_WRITE(0x38, g_rhythm_vol[2]);
}

static bool cmd_rhythm(uint8_t ch, MUSICA_CH *c, uint8_t cmd, const uint8_t **pp)
{
  const uint8_t *p = *pp;
  uint16_t len;
  uint8_t reg, val;

  (void)ch;
  if ((cmd & 0xE0) == 0x20)          /* 001xxxxx: trigger + length */
  {
    len = read_len(&p);
    if (len == 0) len = 1;
    OPLL_WRITE(0x0E, 0x20);          /* clear key bits so the same sound can retrigger */
    OPLL_WRITE(0x0E, (uint8_t)(0x20 | (cmd & 0x1F)));
    c->note_length = len;
    c->gate = 0;
    *pp = p;
    return true;
  }
  if ((cmd & 0xE0) == 0xA0)            /* 101xxxxx: volume, 1 byte */
  {
    val = *p++ & 0x0F;
    rhythm_volume(cmd & 0x1F, val);
  }
  else if (cmd == 0xC0)               /* direct register write */
  {
    reg = *p++;
    val = *p++;
    OPLL_WRITE(reg, val);
  }
  /* anything else: ignore, no argument */
  *pp = p;
  return false;
}

static bool next_block(MUSICA_CH *c)
{
  const uint8_t *s;
  uint16_t blk, off;

  if (g_legacy) return false;          /* one stream per channel, no sequence list */

  if (c->seq_pos + 3 > g_song_size) return false;
  s = SONG_BASE + c->seq_pos;
  blk = read16(s);
  if (blk == 0 || !rel(blk, &off)) return false; /* 0000h = end of sequence */
  c->block_start = off;
  c->pos = off;
  c->repeats_left = s[2] ? s[2] : 1;       /* ASSUMPTION: 0 plays once */
  c->seq_pos += 3;
  return true;
}

static void run_commands(uint8_t ch)
{
  MUSICA_CH *c = &g_ch[ch];
  const uint8_t *p;
  uint8_t guard = 255;               /* protects against empty blocks */
  uint8_t cmd;
  bool timed;

  while (c->active && guard--)
  {
    if (c->pos >= g_song_size) { end_channel(ch); return; }
    p = SONG_BASE + c->pos;
    cmd = *p++;

    if (cmd == 0xFF)
    {             /* end of block */
      if (c->repeats_left > 1)
      {
        c->repeats_left--;
        c->pos = c->block_start;
      } else if (!next_block(c))
      {
        end_channel(ch);
      }
      continue;
    }

    timed = is_rhythm(ch) ? cmd_rhythm(ch, c, cmd, &p)
                : cmd_melody(ch, c, cmd, &p);
    c->pos = (uint16_t)(p - SONG_BASE);
    if (timed) return;
  }
}

static void process_channel(uint8_t ch)
{
  MUSICA_CH *c = &g_ch[ch];

  if (c->note_length)
  {
    c->note_length--;
    if (c->gate && --c->gate == 0)
      key_off(ch);
  }
  if (c->note_length == 0)
    run_commands(ch);              /* loops until a note / wait starts */

  if (c->active)
    lfo_tick(ch);
  if (ch >= CH_PSG_START && c->active)
    env_tick(ch);
}

/* =========================================================
 * Loading
 * ========================================================= */

static uint16_t guess_base(void)
{
  static const uint16_t cand[2] = { MUSICA_DEFAULT_BASE, MUSICA_ALT_BASE };
  uint16_t lo = 0xFFFF, a;
  uint8_t i;

  for (i = 0; i < MUSICA_MAX_CHANNELS; i++)
  {
    a = g_header.seq_ptr[i];
    if (a && a < lo) lo = a;
  }
  if (lo == 0xFFFF) return MUSICA_DEFAULT_BASE;
  for (i = 0; i < 2; i++)
  {
    if (lo == (uint16_t)(cand[i] + MUSICA_HEADER_SIZE))
      return cand[i];
  }
  return (lo >= MUSICA_HEADER_SIZE) ? (uint16_t)(lo - MUSICA_HEADER_SIZE) : 0;
}

/* Older files (e.g. BC25.BGM) have no mode byte and no sequence lists: the data starts
   with one pointer per FM channel (9 words), and each pointer is the start of that
   channel's command stream, which ends with FFh.  The first stream starts right after
   the pointer table, which is how the number of channels is found. */
static bool read_legacy_header(uint16_t base)
{
  uint16_t first = read16(SONG_BASE);
  uint16_t table, p, prev = 0;
  uint8_t  n, i;

  if (first < base) return false;
  table = (uint16_t)(first - base);
  if (table < 2 || table > 2 * MUSICA_MAX_CHANNELS || (table & 1)) return false;
  n = (uint8_t)(table >> 1);
  for (i = 0; i < n; i++)
  {
    p = read16(SONG_BASE + i * 2);
    if (p < base || p < prev) return false;
    if ((uint16_t)(p - base) < table || (uint16_t)(p - base) >= g_song_size) return false;
    g_header.seq_ptr[i] = p;
    prev = p;
  }
  for (; i < MUSICA_MAX_CHANNELS; i++)
    g_header.seq_ptr[i] = 0;
  g_header.mode = 1;               /* all channels are melody channels */
  return true;
}

