/*
 * FMP: FM Player (PLAY6 / FMC data: .OPI .OVI .OZI .FMD) player for RoboPlay
 *
 * Not yet done: ADPCM and FM3 extension parts, PPZ8/PDZF. Commands for those
 * are skipped with the right size.
 */
#include <string.h>

#include "player_interface.h"
#include "fmp.h"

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
  return "FMP player V1.0 by RoboSoft";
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
 * Return the description of the currently loaded song.
 * ========================================================= */
const char* get_song_description(void)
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
  return 0;
}

 /* =========================================================
 * Player interface: get_refresh_rate
 *
 * Returns the playback refresh rate required by this player in Hz.
 * ========================================================= */
 float get_refresh_rate(void)
{
  // 3472.22 / (256 - timer B) Hz. Calculated in fixed point and packed into an IEEE 754
  // float by hand, which keeps the soft float library out of the player.
  const uint16_t n = 256 - g_timer_b;
  uint32_t num = 227555409UL;         /* 3472.22 * 65536 */
  uint32_t rem = 0;
  uint32_t q = 0;
  uint8_t e = 16;
  uint8_t i;
  union { uint32_t bits; float value; } result;

  for(i = 0; i < 32; i++)
  {
    rem = (rem << 1) | (num >> 31);
    num <<= 1;
    q <<= 1;
    if(rem >= n)
    {
      rem -= n;
      q |= 1;
    }
  }

  /* q has 16 fractional bits, normalise to 24 significant bits */
  while(q < 0x800000UL) { q <<= 1; e++; }
  while(q >= 0x1000000UL) { q >>= 1; e--; }

  result.bits = (q & 0x7FFFFFUL) | ((uint32_t)(150 - e) << 23);
  return result.value;
}

/* Octave and semitone of a note, without a division */
static uint8_t split_note(uint8_t note, uint8_t *semitone)
{
  uint8_t octave = 0;

  while(note >= 12)
  {
    note -= 12;
    octave++;
  }
  *semitone = note;
  return octave;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char* const file_name)
{
  uint16_t bytes;
  uint16_t offset;
  uint32_t total = 0;
  uint8_t version;
  uint8_t flags;
  uint8_t i;

  g_size = 0;
  g_segment_count = 1;
  g_segment_list[0] = g_player_interface->memory_get_initial_segment();
  g_player_interface->memory_activate_segment(g_segment_list[0]);

  g_player_interface->file_open(file_name);
  for(;;)
  {
    bytes = g_player_interface->file_read_to_segment(0, SONG_DATA_SIZE);
    total += bytes;
    if(bytes < SONG_DATA_SIZE)
      break;

    g_segment_list[g_segment_count] = g_player_interface->memory_allocate_segment();
    g_player_interface->memory_activate_segment(g_segment_list[g_segment_count++]);
  }
  g_player_interface->file_close();

  g_current = 0xFF;
  if(total < 0x2C || total > 0xFFFF)
    return false;
  g_size = (uint16_t)total;

  /* No tables for the parts a format does not have */
  for(i = 0; i < FMP_PARTS; i++)
    g_part_ptr[i] = g_loop_ptr[i] = 0xFFFF;
  g_rhythm_ptr = g_rhythm_loop = 0xFFFF;

  offset = read_word(0);
  if(offset > g_size - 4)
    return false;

  if(read_byte(offset) == 'F' && read_byte(offset + 1) == 'M' && read_byte(offset + 2) == 'C')
  {
    version = read_byte(offset + 3);
    g_data_version = version & 0x0F;

    if(version <= 0x29)                /* format 1: FM 1-3, SSG */
    {
      if(g_size < 0x1C) return false;
      read_table(0x02, 3, &g_part_ptr[0]);
      read_table(0x08, 3, &g_part_ptr[6]);
      read_table(0x0E, 3, &g_loop_ptr[0]);
      read_table(0x14, 3, &g_loop_ptr[6]);
      g_bar = read_byte(0x1A);
      flags = read_byte(0x1B);
      g_fm_tone_ptr = 0x1C;
    }
    else if(version <= 0x49)           /* format 2 */
    {
      if(g_size < 0x32) return false;
      read_table(0x02, 6, &g_part_ptr[0]);
      read_table(0x0E, 3, &g_part_ptr[6]);
      g_rhythm_ptr = read_word(0x14);
      read_table(0x18, 6, &g_loop_ptr[0]);
      read_table(0x24, 3, &g_loop_ptr[6]);
      g_rhythm_loop = read_word(0x2A);
      g_bar = read_byte(0x2E);
      flags = read_byte(0x2F);
      g_fm_tone_ptr = 0x32;
    }
    else if(version <= 0x69)           /* format 3 */
    {
      if(g_size < 0x66) return false;
      read_table(0x02, 6, &g_part_ptr[0]);
      read_table(0x0E, 3, &g_part_ptr[6]);
      g_rhythm_ptr = read_word(0x14);
      read_table(0x30, 6, &g_loop_ptr[0]);
      read_table(0x3C, 3, &g_loop_ptr[6]);
      g_rhythm_loop = read_word(0x42);
      g_bar = read_byte(0x5E);
      flags = read_byte(0x5F);
      g_fm_tone_ptr = 0x66;
    }
    else
      return false;
  }
  else if(read_byte(offset) == 'E' && read_byte(offset + 1) == 'L' && read_byte(offset + 2) == 'F')
  {
    if(g_size < 0x2E) return false;      /* PLAY6 data */
    g_data_version = 0x07;
    read_table(0x02, 6, &g_part_ptr[0]);
    read_table(0x0E, 3, &g_part_ptr[6]);
    g_rhythm_ptr = read_word(0x14);
    read_table(0x16, 6, &g_loop_ptr[0]);
    read_table(0x22, 3, &g_loop_ptr[6]);
    g_rhythm_loop = read_word(0x28);
    g_bar = read_byte(0x2A);
    flags = read_byte(0x2B);
    g_fm_tone_ptr = 0x2E;
  }
  else
    return false;

  g_flag_q = flags & 0x01;
  g_flag_octave_fix = flags & 0x04;

  /* The SSG tone table pointer sits right before the signature */
  g_ssg_tone_ptr = (offset >= 2) ? read_word(offset - 2) : 0xFFFF;

  g_player_interface->use_audio_type(AUDIO_TYPE_OPNA);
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
  FMP_PART *p;

  subsong;
  g_current = 0xFF;

  g_ssg_mix = 0x38;
  g_fm_vol = (uint8_t)-8;             /* the OPNA FM output is 6 dB lower than the OPN */
  g_rand71 = 0;

  OPNA_WRITE(0, 0x07, g_ssg_mix);
  OPNA_WRITE(0, 0x29, 0x83);          /* enable six FM channels */
  OPNA_WRITE(0, 0x10, 0xBF);          /* rhythm off */
  OPNA_WRITE(0, 0x22, 0x00);          /* hardware LFO off */
  OPNA_WRITE(0, 0x27, 0x30);

  for(i = 0; i < FMP_PARTS; i++)
  {
    p = &g_parts[i];
    memset(p, 0, sizeof(FMP_PART));
    p->ssg = (i >= FMP_FM_PARTS);
    p->default_len = g_bar >> 2;
    p->gate_cmp = 1;
    p->gate_cnt = 8;
    p->prev_note = 0x61;
    p->curr_vol = 0xFF;

    if(!p->ssg)
    {
      p->out = (i < 3) ? i : i + 1;   /* 0, 1, 2, 4, 5, 6 */
      p->current_vol = p->actual_vol = 0x1A;
      p->pan = 0xC0;
      fm_write(p, 0xB4, 0xC0);
      fm_key(p, false);
    }
    else
    {
      p->out = i - FMP_FM_PARTS;
      p->current_vol = 0x0E;
      ssg_vol(p);
      p->env[0] = p->env[1] = p->env[2] = p->env[3] = 0xFF;
      p->env[4] = 0;
      p->env[5] = 0x0A;
      memcpy(p->envbak, p->env, 6);
      OPNA_WRITE(0, 8 + p->out, 0);
    }

    p->ptr = g_part_ptr[i];
    p->loop_ptr = g_loop_ptr[i];
    if(p->ptr == 0xFFFF || p->ptr >= g_size)
    {
      p->ptr = 0;
      p->off = true;
    }
  }

  /* Rhythm part */
  p = &g_rhythm;
  memset(p, 0, sizeof(FMP_PART));
  p->rhythm = true;
  p->default_len = g_bar >> 2;
  p->tonelen_cnt = 1;
  p->ptr = g_rhythm_ptr;
  p->loop_ptr = g_rhythm_loop;
  if(p->ptr == 0xFFFF || p->ptr >= g_size)
  {
    p->ptr = 0;
    p->off = true;
  }
  g_rh_mask = 0x3F;
  g_rh_tl = 0x3C;
  OPNA_WRITE(0, 0x11, g_rh_tl);
  for(i = 0; i < 6; i++)
  {
    g_rh_vol[i] = 0x1C;
    g_rh_pan[i] = 0xC0;
    rhythm_pan_vol(i);
  }

  g_timer_b = FMP_DEFAULT_TB;
  g_player_interface->update_refresh_rate();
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
  uint8_t i;
  FMP_PART *p;
  bool playing = false;

  g_current = 0xFF;                   /* don't rely on the mapping between ticks */

  for(i = 0; i < FMP_PARTS; i++)
  {
    p = &g_parts[i];
    if(p->off) continue;

    part_cmd(p);
    if(!p->off)
    {
      if(p->ssg) part_ssg(p);
      else part_fm(p);
    }
    if(!p->off) playing = true;
  }

  if(!g_rhythm.off)
  {
    part_rhythm(&g_rhythm);
    if(!g_rhythm.off) playing = true;
  }

  return playing;
}

/* =========================================================
 * Support functions
 * ========================================================= */

/* =========================================================
 * Song data access (positions are file positions)
 * ========================================================= */

static void select_segment(const uint16_t pos)
{
  const uint8_t index = (uint8_t)(pos >> 14);

  if(index != g_current)
  {
    g_current = index;
    g_player_interface->memory_activate_segment(g_segment_list[index]);
  }
}

static uint8_t read_byte(const uint16_t pos)
{
  select_segment(pos);
  return SONG_BASE[pos & (SONG_DATA_SIZE - 1)];
}

static void write_byte(const uint16_t pos, const uint8_t value)
{
  select_segment(pos);
  SONG_BASE[pos & (SONG_DATA_SIZE - 1)] = value;
}

static uint16_t read_word(const uint16_t pos)
{
  const uint8_t low = read_byte(pos);
  return low | ((uint16_t)read_byte(pos + 1) << 8);
}

/* Next byte of a part; reading past the end gives a loop/end command */
static uint8_t load8(FMP_PART *p)
{
  if(p->ptr >= g_size)
  {
    p->ptr = 0xFFFF;
    return 0x74;
  }
  return read_byte(p->ptr++);
}

static uint16_t load16(FMP_PART *p)
{
  const uint8_t low = load8(p);
  return low | ((uint16_t)load8(p) << 8);
}

/* Same for the rhythm part, where the end command is 0x93 */
static uint8_t load8_rhythm(FMP_PART *p)
{
  if(p->ptr >= g_size)
  {
    p->ptr = 0xFFFF;
    return 0x93;
  }
  return read_byte(p->ptr++);
}

/* =========================================================
 * Load
 * ========================================================= */

static void read_table(const uint16_t first, const uint8_t count, uint16_t *dest)
{
  uint8_t i;
  for(i = 0; i < count; i++)
    dest[i] = read_word(first + i * 2);
}


/* =========================================================
 * Register access
 * ========================================================= */

static void fm_write(const FMP_PART *p, const uint8_t reg, const uint8_t value)
{
  OPNA_WRITE((p->out & 4) ? 1 : 0, reg + (p->out & 3), value);
}

static void fm_key(const FMP_PART *p, const bool on)
{
  OPNA_WRITE(0, 0x28, on ? (0xF0 | p->out) : p->out);
}

static void ssg_volume_out(FMP_PART *p, const uint8_t value)
{
  OPNA_WRITE(0, 8 + p->out, value);
  p->curr_vol = value;
}

static uint16_t fm_freq(const uint8_t note)
{
  uint8_t semitone;
  const uint8_t octave = split_note(note, &semitone);

  return fm_freq_table[semitone] + ((uint16_t)octave << 11);
}

static uint16_t ssg_freq(const FMP_PART *p, const uint8_t note)
{
  uint8_t semitone;

  split_note(note, &semitone);
  return p->detune + ssg_freq_table[semitone];
}

static uint8_t ssg_octave(const uint8_t note)
{
  uint8_t semitone;

  return split_note(note, &semitone);
}

/* =========================================================
 * Volume
 * ========================================================= */

static void fm_vol(const FMP_PART *p)
{
  uint8_t pvol = p->actual_vol + g_fm_vol;
  uint8_t svol;
  uint8_t s;

  if(pvol & 0x80)
    pvol = (g_fm_vol & 0x80) ? 0 : 0x7F;

  for(s = 0; s < 4; s++)
  {
    if(!(p->slot_vol_mask & (1 << s))) continue;
    svol = pvol - p->slot_rel_vol[s];
    if(svol & 0x80)
      svol = (p->slot_rel_vol[s] & 0x80) ? 0x7F : 0;
    if(g_data_version >= 6)
    {
      svol += p->tone_tl[s];
      if(svol & 0x80) svol = 0x7F;
    }
    fm_write(p, 0x40 + 4 * s, svol);
  }
}

static void fm_relvol(FMP_PART *p, const uint8_t vol)
{
  uint8_t value = p->current_vol - vol;

  if(value & 0x80)
    value = (vol & 0x80) ? 0x7F : 0;
  p->current_vol = value;
  p->actual_vol = value;
  fm_vol(p);
}

/* Writes the level of every operator: carriers follow the volume, the others the tone */
static void fm_update_slot_vol(const FMP_PART *p)
{
  uint8_t pvol = p->actual_vol + g_fm_vol;
  uint8_t svol;
  uint8_t s;

  if(pvol & 0x80)
    pvol = (g_fm_vol & 0x80) ? 0 : 0x7F;

  for(s = 0; s < 4; s++)
  {
    if(!(p->slot_vol_mask & (1 << s)))
    {
      svol = p->tone_tl[s] - p->slot_rel_vol[s];
      if(svol & 0x80)
        svol = (p->slot_rel_vol[s] & 0x80) ? 0x7F : 0;
    }
    else
    {
      svol = pvol;
      if(g_data_version >= 6)
      {
        svol -= p->slot_rel_vol[s];
        if(svol & 0x80)
          svol = (p->slot_rel_vol[s] & 0x80) ? 0x7F : 0;
        svol += p->tone_tl[s];
        if(svol & 0x80) svol = 0x7F;
      }
    }
    fm_write(p, 0x40 + 4 * s, svol);
  }
}

/* ((volume - 1) << 8) / volume for volume 1-16 */
static const uint8_t ssg_vol_table[16] =
{
  0, 128, 170, 192, 204, 213, 219, 224, 227, 230, 232, 234, 236, 237, 238, 240
};

static void ssg_vol(FMP_PART *p)
{
  p->vol = ssg_vol_table[(p->current_vol - 1) & 0x0F];
}

/* =========================================================
 * Key on/off and SSG envelope
 * ========================================================= */

static void keyoff(FMP_PART *p)
{
  p->tie_cont = false;
  if(!p->ssg)
    fm_key(p, false);
  else
  {
    p->curr_vol = 0xFF;
    if(!p->env[5]) p->actual_vol = 0;
    p->f_portamento = true;
    p->f_attack = false;
  }
}

static void env_reset(FMP_PART *p)
{
  uint8_t vol = p->env[0];

  p->f_decay = p->f_sustain = p->f_release = false;
  if(vol >= p->vol)
  {
    p->f_decay = true;
    vol = p->vol;
  }
  p->actual_vol = vol;
  if(p->env[3] >= p->vol)
    p->f_sustain = true;
}

static void keyon_pre(FMP_PART *p)
{
  uint8_t tonelen;
  uint8_t shift = 0;

  if(g_flag_q)
  {
    tonelen = p->tonelen_cnt;
    if(tonelen < 0x10) shift = 3;
    tonelen <<= shift;
    tonelen >>= 3;
    tonelen *= p->gate_cnt;
    tonelen >>= shift;
    p->gate_cmp = p->tonelen_cnt - tonelen;
  }

  p->keyon = true;
  if(p->ssg && !p->tie_cont)
  {
    p->f_portamento = false;
    env_reset(p);
  }
}

static void env_adsr(FMP_PART *p)
{
  uint16_t nv;

  if(!p->f_decay)
  {
    nv = (uint16_t)p->actual_vol + p->env[1];
    if(!(nv & 0x100) && p->vol > nv)
    {
      p->actual_vol = (uint8_t)nv;
      return;
    }
    p->actual_vol = p->vol;
    p->f_decay = true;
  }

  if(!p->f_sustain)
  {
    nv = (uint16_t)p->actual_vol - p->env[2];
    if(!(nv & 0x100) && p->env[3] < nv)
    {
      p->actual_vol = (uint8_t)nv;
      return;
    }
    p->actual_vol = p->env[3];
    p->f_sustain = true;
  }

  if(p->f_release) return;
  nv = (uint16_t)p->actual_vol - p->env[4];
  if(!(nv & 0x100))
  {
    p->actual_vol = (uint8_t)nv;
    return;
  }
  p->actual_vol = 0;
  p->f_release = true;
  p->f_attack = false;
}

static void ssg_env(FMP_PART *p)
{
  uint16_t nv;
  uint8_t out;

  if(p->f_attack)
    env_adsr(p);
  else if(!p->f_portamento)
    return;
  else if(!p->f_release)
  {
    nv = (uint16_t)p->actual_vol - p->env[5];
    if(!(nv & 0x100))
      p->actual_vol = (uint8_t)nv;
    else
    {
      p->actual_vol = 0;
      p->f_release = true;
      p->f_portamento = false;
    }
  }

  out = (uint8_t)(((uint16_t)p->actual_vol * p->current_vol) >> 8);
  if(out != p->curr_vol)
    ssg_volume_out(p, out);
}

/* =========================================================
 * LFO
 * ========================================================= */

static uint8_t rand71(void)
{
  const uint8_t v = g_rand71;

  g_rand71 = (v >> 1) | ((((v >> 7) ^ (v >> 5) ^ (v >> 4) ^ (v >> 3) ^ 1) & 1) << 7);
  return g_rand71;
}

static void init_lfo(FMP_LFO *l)
{
  int16_t rate2 = (int16_t)l->rate;

  l->delay_cnt = l->delay;
  l->speed_cnt = 1;
  l->depth_cnt = l->depth >> 1;
  if(l->waveform != 0)
  {
    rate2 *= l->depth;
    if(l->waveform == 4)               /* staircase */
    {
      rate2 >>= 1;
      l->depth_cnt = 1;
    }
  }
  if(l->waveform == 6)                 /* random */
    rate2 = 0;
  l->rate2 = (uint16_t)rate2;
}

static void init_lfo_pqr(FMP_PART *p)
{
  if(p->f_p) init_lfo(&p->lfo[0]);
  if(p->f_q) init_lfo(&p->lfo[1]);
  if(p->f_r) init_lfo(&p->lfo[2]);
}

/* One step of a pitch LFO */
static void lfo_calc(FMP_PART *p, const uint8_t num)
{
  FMP_LFO *l = &p->lfo[num];
  uint8_t waveform = l->waveform;
  uint8_t r;
  uint16_t a;

  if(waveform > 6) waveform = 0;
  if(!l->delay) return;

  if(waveform == 3 && !l->depth_cnt)   /* linear, finished */
    return;

  if(--l->delay_cnt) return;
  l->delay_cnt = 1;
  if(--l->speed_cnt) return;
  l->speed_cnt = l->speed;

  switch(waveform)
  {
    case 0:                            /* triangle */
    case 5:
      p->actual_freq += l->rate2;
      if(--l->depth_cnt) return;
      l->depth_cnt = l->depth;
      l->rate2 = -l->rate2;
      return;
    case 1:                            /* sawtooth */
      p->actual_freq += l->rate;
      if(--l->depth_cnt) return;
      l->depth_cnt = l->depth;
      p->actual_freq -= l->rate2;
      return;
    case 2:                            /* square */
      p->actual_freq += (uint16_t)((int16_t)l->rate2 >> (l->depth_cnt != 0));
      if(l->depth_cnt) l->depth_cnt = 0;
      l->rate2 = -l->rate2;
      return;
    case 3:                            /* linear */
      p->actual_freq += l->rate;
      l->depth_cnt--;
      return;
    case 4:                            /* staircase */
      p->actual_freq += l->rate2;
      if(--l->depth_cnt) return;
      l->depth_cnt = 2;
      l->rate2 = -l->rate2;
      return;
    default:                           /* random */
      if(!l->rate) return;
      r = rand71();
      a = (l->rate >> 1) - (uint16_t)(((uint16_t)r * l->depth_cnt) % l->rate);
      l->depth_cnt = r;
      p->actual_freq -= l->rate2;
      p->actual_freq += a;
      l->rate2 = a;
      return;
  }
}

static void part_wlfo(FMP_PART *p)
{
  FMP_WLFO *w = &p->wlfo;
  uint8_t i;
  uint8_t tl;

  if(!w->delay) return;
  if(--w->delay_cnt) return;
  w->delay_cnt = 1;
  if(--w->speed_cnt) return;
  w->speed_cnt = w->speed;

  w->rate_curr += w->rate;
  for(i = 0; i < 4; i++)
  {
    if(!(w->sync & (1 << i))) continue;
    tl = p->tone_tl[i] + w->rate_curr;
    if(tl & 0x80)
      tl = (w->rate_curr & 0x80) ? 0 : 0x7F;
    fm_write(p, 0x40 + 4 * i, tl);
  }
  if(!--w->depth_cnt)
  {
    w->depth_cnt = w->depth;
    w->rate = -w->rate;
  }
}

static void part_hlfo(FMP_PART *p)
{
  OPNA_WRITE(0, 0x22, p->hlfo_freq);
  p->pan = (p->pan & 0xC0) | p->hlfo_apms;
  fm_write(p, 0xB4, p->pan);
}

/* Initialises the W LFO, the volume and the A LFO at the start of a note */
static void init_lfo_awe(FMP_PART *p)
{
  if(p->f_w && (p->wlfo.sync & 0x80))
  {
    uint8_t s;
    for(s = 0; s < 4; s++)
      if(p->wlfo.sync & (1 << s))
        fm_write(p, 0x40 + 4 * s, p->tone_tl[s]);
    p->wlfo.delay_cnt = p->wlfo.delay;
    p->wlfo.depth_cnt = p->wlfo.depth;
    p->wlfo.rate_curr = 0;
    p->wlfo.rate = p->wlfo.rate_orig;
  }

  if(p->f_a || p->f_e || p->current_vol != p->actual_vol)
  {
    p->actual_vol = p->current_vol;
    fm_update_slot_vol(p);
  }

  p->alfo.delay_cnt = p->alfo.delay;
  p->alfo.depth_cnt = p->alfo.depth;
  p->alfo.speed_cnt = p->alfo.speed;
  p->alfo.rate = p->alfo.rate_orig;

  if(p->hlfo_freq & 0x80)
  {
    OPNA_WRITE(0, 0x22, 0);
    p->hlfo_delay_cnt = p->hlfo_delay;
    if(!p->hlfo_delay_cnt)
      part_hlfo(p);
  }
}

static void part_lfo(FMP_PART *p)
{
  uint8_t vol;

  if(p->f_p) lfo_calc(p, 0);
  if(p->f_q) lfo_calc(p, 1);
  if(p->f_r) lfo_calc(p, 2);

  if(p->ssg) return;

  if((p->hlfo_freq & 0x04) && p->hlfo_delay_cnt)
  {
    if(!--p->hlfo_delay_cnt)
      part_hlfo(p);
  }

  if(p->f_w)
    part_wlfo(p);

  if(p->f_a || p->f_e)
  {
    if(!p->alfo.delay) return;
    if(--p->alfo.delay_cnt) return;
    p->alfo.delay_cnt = 1;
    if(--p->alfo.speed_cnt) return;
    p->alfo.speed_cnt = p->alfo.speed;

    vol = p->actual_vol + p->alfo.rate;
    if(vol & 0x80)
      vol = (p->alfo.rate & 0x80) ? 0 : 0x7F;
    p->actual_vol = vol;

    if(!p->f_e)
    {
      fm_vol(p);
      if(--p->alfo.depth_cnt) return;
      p->alfo.depth_cnt = p->alfo.depth;
      p->alfo.rate = -p->alfo.rate;
    }
    else
    {
      fm_key(p, false);
      fm_vol(p);
      fm_key(p, true);
      p->alfo.speed_cnt = p->alfo.depth_cnt;
      if(p->alfo.speed == p->alfo.speed_cnt)
        p->alfo.depth_cnt = p->alfo.depth;
      else
        p->alfo.depth_cnt = p->alfo.speed;
    }
  }
}

/* =========================================================
 * Pitch bend
 * ========================================================= */

static void pit_end(FMP_PART *p)
{
  if(p->ssg)
  {
    p->octave = ssg_octave(p->pit_target_note);
    p->actual_freq = ssg_freq(p, p->pit_target_note);
  }
  else
  {
    const uint8_t d0 = p->lfo[0].delay_cnt;
    const uint8_t d1 = p->lfo[1].delay_cnt;
    const uint8_t d2 = p->lfo[2].delay_cnt;

    init_lfo_pqr(p);
    p->lfo[0].delay_cnt = d0;
    p->lfo[1].delay_cnt = d1;
    p->lfo[2].delay_cnt = d2;
    p->actual_freq = p->pit_target_freq;
  }
  p->pit_rate = 0;
  p->pitchbend = false;
  p->prev_note = p->pit_target_note;
}

static void part_pit(FMP_PART *p)
{
  uint16_t rate;
  uint16_t freq;

  if(--p->pit_delay) return;
  p->pit_delay = 1;
  if(--p->pit_speed_cnt) return;
  p->pit_speed_cnt = p->pit_speed;

  rate = p->pit_rate;
  if(rate & 0x80) rate |= 0xFF00;
  if(!rate) return;

  freq = p->actual_freq + rate;
  if(!(rate & 0x8000))                 /* up */
  {
    if(p->ssg)
    {
      if((freq >> p->octave) <= p->pit_target_freq) p->actual_freq = freq;
      else pit_end(p);
    }
    else
    {
      if(freq < p->pit_target_freq) p->actual_freq = freq;
      else pit_end(p);
    }
  }
  else                                 /* down */
  {
    if(p->ssg)
    {
      if((freq >> p->octave) >= p->pit_target_freq) p->actual_freq = freq;
      else pit_end(p);
    }
    else
    {
      if(freq > p->pit_target_freq) p->actual_freq = freq;
      else pit_end(p);
    }
  }
}

/* =========================================================
 * Parts, one tick
 * ========================================================= */

static void part_fm(FMP_PART *p)
{
  uint16_t freq;
  uint16_t fnum;

  if(p->lfo_sync)
  {
    init_lfo_pqr(p);
    init_lfo_awe(p);
    p->actual_freq = fm_freq(p->prev_note);
    p->lfo_sync = false;
  }

  /* Keep the F-number inside its octave */
  if(p->pitchbend || g_flag_octave_fix)
  {
    fnum = p->actual_freq & 0x7FF;
    if(fnum > 0x4D3)
    {
      p->actual_freq += 0x800;
      p->actual_freq -= 0x269;
    }
    else if(fnum < 0x26A)
    {
      p->actual_freq -= 0x800;
      p->actual_freq += 0x269;
      if(p->actual_freq & 0x8000)
        p->actual_freq = 0x200;
    }
  }

  freq = p->actual_freq + p->detune;
  if(freq != p->prev_freq)
  {
    p->prev_freq = freq;
    fm_write(p, 0xA4, freq >> 8);
    fm_write(p, 0xA0, (uint8_t)freq);
  }

  if(p->keyon)
  {
    p->keyon = false;
    if(p->f_lfo)                       /* an LFO was set during the note */
    {
      p->actual_freq = fm_freq(p->prev_note);
      p->prev_freq = 0;
      p->f_lfo = false;
    }
    fm_key(p, true);
  }

  part_lfo(p);
}

static void part_ssg(FMP_PART *p)
{
  uint16_t freq;

  if(p->lfo_sync)
  {
    init_lfo_pqr(p);
    p->octave = ssg_octave(p->prev_note);
    p->actual_freq = ssg_freq(p, p->prev_note);
    p->lfo_sync = false;
  }

  if(p->keyon)
  {
    p->keyon = false;
    if(p->f_lfo)
    {
      p->octave = ssg_octave(p->prev_note);
      p->actual_freq = ssg_freq(p, p->prev_note);
      p->prev_freq = 0;
      p->f_lfo = false;
    }
    p->f_attack = true;
  }

  ssg_env(p);

  freq = p->actual_freq >> p->octave;
  if(freq != p->prev_freq)
  {
    p->prev_freq = freq;
    OPNA_WRITE(0, p->out * 2, (uint8_t)freq);
    OPNA_WRITE(0, p->out * 2 + 1, (uint8_t)(freq >> 8));
  }

  part_lfo(p);
}

static void part_end(FMP_PART *p)
{
  p->off = true;
  if(p->rhythm) return;

  p->prev_note = 0x61;
  if(p->ssg)
  {
    p->actual_vol = 0;
    keyoff(p);
    ssg_volume_out(p, 0);
  }
  else
    keyoff(p);
}

/* Loop point or end of a part. Returns true when the part continues */
static bool cmd_end(FMP_PART *p)
{
  if(p->loop_ptr && p->loop_ptr != 0xFFFF)
  {
    p->ptr = p->loop_ptr;
    return true;
  }
  part_end(p);
  return false;
}

static void set_timer_b(const uint8_t value)
{
  if(value != g_timer_b)
  {
    g_timer_b = value;
    g_player_interface->update_refresh_rate();
  }
}

static void skip(FMP_PART *p, const uint8_t count)
{
  p->ptr += count;
}

static void sync_part(FMP_PART *p)
{
  if(p->sync != 1) p->sync = 0;
}

/* Pitch LFO set command P, Q, R */
static void cmd_lfo(FMP_PART *p, FMP_LFO *l)
{
  l->delay = load8(p);
  l->speed = load8(p);
  l->rate = (int16_t)(int8_t)load8(p);
  l->rate2 = l->rate;
  l->depth = load8(p);
  l->waveform = load8(p);
  if(l->waveform == 6)
    l->rate = (l->rate & 0xFF) * l->depth;
  p->f_lfo = true;
  init_lfo_pqr(p);
}

/* Executes command cmd (0x62-0x7F). Returns false when the part has to stop for this tick */
static bool exec(FMP_PART *p, const uint8_t cmd)
{
  uint8_t value;
  uint8_t b;
  uint16_t w;
  uint8_t i;

  switch(cmd)
  {
    case 0x62:                        /* tempo */
      set_timer_b(load8(p));
      break;

    case 0x63:                        /* FM: volume (TL), SSG: mixer */
      value = load8(p);
      if(!p->ssg)
      {
        p->current_vol = p->actual_vol = value;
        fm_vol(p);
      }
      else if(value & 0x80)
      {
        g_ssg_mix &= value;
        g_ssg_mix |= load8(p);
        OPNA_WRITE(0, 0x07, g_ssg_mix);
      }
      else
        skip(p, 3);
      break;

    case 0x64:                        /* [ count, backward offset, saved count */
      value = load8(p);
      if(--value)
      {
        write_byte(p->ptr - 1, value);
        w = load16(p);
        p->ptr -= w;
      }
      else
      {
        p->ptr += 3;
        if(p->ptr < g_size)
          write_byte(p->ptr - 4, read_byte(p->ptr - 1));
      }
      break;

    case 0x65:                        /* : leave the loop on its last pass */
      w = load16(p);
      if(p->ptr + w - 4 >= g_size)
        p->ptr = 0xFFFF;
      else if(read_byte(p->ptr + w - 4) == 1)
      {
        p->ptr += w;
        write_byte(p->ptr - 4, read_byte(p->ptr - 1));
      }
      break;

    case 0x66:                        /* tie */
      p->tie = true;
      p->slur = false;
      break;

    case 0x67:                        /* q */
      value = load8(p);
      if(g_flag_q) p->gate_cnt = value;
      else p->gate_cmp = value;
      break;

    case 0x68:                        /* pitch bend: note, delay, speed, rate */
      value = load8(p) + p->note_diff;
      if(value > 0x60) value = 0;
      p->pit_target_note = value;
      p->pit_target_freq = p->ssg ? (ssg_freq(p, value) >> ssg_octave(value)) : fm_freq(value);
      p->pit_delay = load8(p);
      p->pit_speed = load8(p);
      p->pit_speed_cnt = p->pit_speed;
      value = load8(p);
      p->pit_rate = p->ssg ? (uint8_t)-value : value;
      p->pitchbend = true;
      break;

    case 0x69:                        /* volume */
      value = load8(p);
      if(!p->ssg)
      {
        p->current_vol = p->actual_vol = (value < 16) ? vol_table[value] : 0x7F;
        fm_vol(p);
      }
      else
      {
        p->current_vol = value + 1;
        if(!p->current_vol) p->current_vol = 1;
        ssg_vol(p);
      }
      break;

    case 0x6A:                        /* volume down */
      if(!p->ssg)
        fm_relvol(p, (uint8_t)-3);
      else
      {
        if(p->current_vol > 1) p->current_vol--;
        if(!p->current_vol) p->current_vol = 1;
        ssg_vol(p);
      }
      break;

    case 0x6B:                        /* volume up */
      if(!p->ssg)
        fm_relvol(p, 3);
      else
      {
        if(p->current_vol < 0x10) p->current_vol++;
        ssg_vol(p);
      }
      break;

    case 0x6C:                        /* key on delay */
      p->keyon_delay = load8(p);
      break;

    case 0x6D:                        /* detune */
      value = load8(p);
      p->detune = (int8_t)value;
      break;

    case 0x6E:                        /* poke register */
      w = load8(p);
      value = load8(p);
      OPNA_WRITE((p->out & 4) ? 1 : 0, (uint8_t)w, value);
      break;

    case 0x6F:                        /* sync: start waiting parts */
      value = load8(p);
      if(!(value & 0x80))
      {
        for(i = 0; i < 3; i++)
        {
          if(value & (1 << i)) sync_part(&g_parts[i]);
          if(value & (8 << i)) sync_part(&g_parts[FMP_FM_PARTS + i]);
        }
      }
      else
      {
        for(i = 0; i < 3; i++)
          if(value & (1 << i)) sync_part(&g_parts[3 + i]);
        if(value & 0x10) sync_part(&g_rhythm);
      }
      break;

    case 0x70:                        /* wait for sync */
      p->sync = 2;
      return false;

    case 0x71:                        /* FM tone, SSG: envelope reset */
      value = load8(p);
      if(p->ssg)
        memcpy(p->env, p->envbak, 6);
      else
      {
        const uint16_t tone = g_fm_tone_ptr + value * 25;
        uint8_t s;
        uint8_t group;
        uint8_t fbalg;

        for(s = 0; s < 4; s++)
        {
          fm_write(p, 0x80 + 4 * s, 0x0F);
          p->slot_rel_vol[s] = 0;
          p->tone_tl[s] = read_byte(tone + 4 + s);
        }
        for(group = 0; group < 6; group++)
          for(s = 0; s < 4; s++)
            fm_write(p, 0x30 + group * 0x10 + 4 * s, read_byte(tone + group * 4 + s));

        fbalg = read_byte(tone + 0x18);
        fm_write(p, 0xB0, fbalg);
        p->slot_vol_mask = alg_vol_table[fbalg & 7];
        fm_vol(p);
      }
      break;

    case 0x72:                        /* default length */
      p->default_len = load8(p);
      break;

    case 0x73:                        /* FM: relative volume, SSG: noise */
      value = load8(p);
      if(!p->ssg)
        fm_relvol(p, value);
      else if(!(value & 0x80))
        OPNA_WRITE(0, 0x06, value);
      break;

    case 0x74:                        /* loop point / end of part */
      return cmd_end(p);

    case 0x75:                        /* LFO switches, FM3 extension */
      value = load8(p);
      if(value & 0x80)
      {
        const bool set = (value & 0x40) != 0;

        if(value & 0x01) p->f_e = set;
        if(value & 0x02) p->f_w = set;
        if(value & 0x04) p->f_a = set;
        if(value & 0x08) p->f_r = set;
        if(value & 0x10) p->f_q = set;
        if(value & 0x20) p->f_p = set;
        if(!set)
        {
          p->actual_freq = p->ssg ? ssg_freq(p, p->prev_note) : fm_freq(p->prev_note);
          p->prev_freq = 0;
        }
        else if(p->f_e)
          p->f_a = false;
      }
      else if((value & 0x40) && (value & 0x20))
        skip(p, 4);
      break;

    case 0x76:                        /* LFO P */
      p->f_p = true;
      cmd_lfo(p, &p->lfo[0]);
      break;

    case 0x77:                        /* LFO Q */
      p->f_q = true;
      cmd_lfo(p, &p->lfo[1]);
      break;

    case 0x78:                        /* LFO R */
      p->f_r = true;
      cmd_lfo(p, &p->lfo[2]);
      break;

    case 0x79:                        /* FM: LFO A, SSG: envelope */
      if(!p->ssg)
      {
        p->f_a = true;
        p->f_e = false;
        p->alfo.delay = p->alfo.delay_cnt = load8(p);
        p->alfo.speed = p->alfo.speed_cnt = load8(p);
        p->alfo.rate = p->alfo.rate_orig = load8(p);
        p->alfo.depth = p->alfo.depth_cnt = load8(p);
      }
      else
      {
        for(i = 0; i < 6; i++)
          p->envbak[i] = load8(p);
        memcpy(p->env, p->envbak, 6);
      }
      break;

    case 0x7A:                        /* slur */
      p->tie = true;
      p->slur = true;
      break;

    case 0x7B:                        /* transpose */
      value = load8(p);
      if(value) p->note_diff += value;
      else p->note_diff = 0;
      break;

    case 0x7C:
      if(p->ssg)                      /* SSG tone */
      {
        value = load8(p);
        w = g_ssg_tone_ptr + value * 6;
        if(g_ssg_tone_ptr != 0xFFFF && w <= g_size - 6)
          for(i = 0; i < 6; i++)
            p->envbak[i] = read_byte(w + i);
        memcpy(p->env, p->envbak, 6);
      }
      else
      {
        value = load8(p);
        if(value & 0x01)              /* hardware LFO */
        {
          b = load8(p);
          w = load8(p);               /* third byte */
          if(w & 0x80)
          {
            if(w & 0x20)
              p->hlfo_delay = b;
            else
            {
              w = (w & 0x7F) >> 3;
              p->hlfo_freq = (p->hlfo_freq & 0xF7) | (uint8_t)w;
              OPNA_WRITE(0, 0x22, p->hlfo_freq);
              if(!w)
              {
                p->pan &= 0xC0;
                fm_write(p, 0xB4, p->pan);
              }
            }
          }
          else
          {
            p->hlfo_delay = b;
            p->hlfo_freq = (uint8_t)w | 0x08;
            p->hlfo_apms = load8(p);
          }
        }
        else if(value & 0x02)         /* LFO W */
        {
          p->f_w = true;
          p->wlfo.delay = p->wlfo.delay_cnt = load8(p);
          p->wlfo.speed = p->wlfo.speed_cnt = load8(p);
          p->wlfo.rate = p->wlfo.rate_orig = load8(p);
          p->wlfo.rate_curr = 0;
          p->wlfo.depth = p->wlfo.depth_cnt = load8(p);
          p->wlfo.sync = load8(p);
        }
        else if(value & 0x04)         /* slot mask (FM3 extension) */
          skip(p, 1);
        else                          /* pan */
        {
          p->pan = (p->pan & 0x3F) | value;
          fm_write(p, 0xB4, p->pan);
        }
      }
      break;

    case 0x7D:
      skip(p, 1);
      break;

    case 0x7E:                        /* song loop count, or relative detune */
      value = load8(p);
      if(!value)
        p->detune += (int8_t)load8(p);
      break;

    case 0x7F:                        /* LFO delay */
      value = load8(p);
      b = load8(p);
      if(value < 3) p->lfo[value].delay = b;
      else if(value == 3) p->alfo.delay = b;
      break;

    default:
      p->ptr = 0xFFFF;
      return true;
  }
  return true;
}

/* Commands E2 and E3: relative FM slot volumes */
static bool exec2(FMP_PART *p, const uint8_t cmd)
{
  uint8_t value;
  uint8_t mask;
  uint8_t s;
  int16_t sum;

  if(p->ssg || cmd > 0xE3)
  {
    p->ptr = 0xFFFF;
    return false;
  }

  value = load8(p);
  mask = load8(p);
  for(s = 0; s < 4; s++)
  {
    if(!(mask & (1 << s))) continue;
    if(cmd == 0xE2)
      p->slot_rel_vol[s] = value;
    else
    {
      sum = p->slot_rel_vol[s] + value;
      if(sum > 0x7F) sum = (value & 0x80) ? 0 : 0x7F;
      p->slot_rel_vol[s] = (uint8_t)sum;
    }
  }

  fm_update_slot_vol(p);
  return true;
}

/* Handle the sequence data of a part for this tick */
static void part_cmd(FMP_PART *p)
{
  uint16_t steps;
  uint8_t cmd;
  uint8_t len;

  if(p->sync > 1) return;

  if(p->sync == 1)
  {
    if(p->keyon_delay_cnt && !--p->keyon_delay_cnt)
      keyon_pre(p);

    /* Gate time */
    if(!p->tie && !p->rest && p->tonelen_cnt && p->tonelen_cnt == p->gate_cmp)
      keyoff(p);

    if(p->pitchbend)
      part_pit(p);

    if(--p->tonelen_cnt) return;

    if(!p->tie)
    {
      keyoff(p);
      p->pitchbend = false;
    }
    else
    {
      p->slur = false;
      p->tie = false;
      p->tie_cont = true;
    }
  }

  p->sync = 1;

  for(steps = 0; steps < FMP_MAX_STEPS; steps++)
  {
    cmd = load8(p);

    if(!(cmd & 0x80))
    {
      if(cmd >= 0x62)
      {
        if(!exec(p, cmd)) return;
        continue;
      }
      len = load8(p);
    }
    else
    {
      cmd &= 0x7F;
      if(cmd >= 0x62)
      {
        if(!exec2(p, cmd | 0x80)) return;
        continue;
      }
      len = p->default_len;
    }

    p->tonelen_cnt = len;

    if(cmd == 0x61)                   /* rest */
    {
      p->tie = false;
      p->pitchbend = false;
      p->tie_cont = false;
      p->rest = true;
      keyoff(p);
      return;
    }

    cmd += p->note_diff;
    p->rest = false;
    p->keyon_delay_cnt = p->keyon_delay;
    if(!p->keyon_delay)
      keyon_pre(p);

    if(!p->tie_cont || cmd != p->prev_note)
    {
      p->lfo_sync = true;
      p->tie_cont = false;
      if(p->slur) keyoff(p);
    }
    p->prev_note = cmd;
    return;
  }

  /* Too many commands without a note: give up on this part */
  part_end(p);
}

/* =========================================================
 * Rhythm
 * ========================================================= */

static void rhythm_pan_vol(const uint8_t i)
{
  OPNA_WRITE(0, 0x18 + i, g_rh_pan[i] | g_rh_vol[i]);
}

static void part_rhythm(FMP_PART *p)
{
  uint16_t steps;
  uint8_t cmd;
  uint8_t i;
  uint8_t vol;

  if(p->sync > 1) return;
  if(p->sync == 1 && --p->tonelen_cnt) return;

  for(steps = 0; steps < FMP_MAX_STEPS; steps++)
  {
    p->sync = 1;
    cmd = load8_rhythm(p);

    if(!(cmd & 0x80))                 /* key on */
    {
      OPNA_WRITE(0, 0x10, cmd & g_rh_mask);
      p->tonelen_cnt = (cmd & 0x40) ? p->default_len : load8(p);
      return;
    }

    i = cmd & 0x07;
    if(cmd & 0x40)                    /* master volume */
    {
      g_rh_tl = cmd & 0x3F;
      OPNA_WRITE(0, 0x11, g_rh_tl);
    }
    else if(cmd & 0x20)               /* pan */
    {
      g_rh_pan[i] = (cmd & 0x18) << 3;
      rhythm_pan_vol(i);
    }
    else if(cmd == 0x90)              /* default length */
      p->default_len = load8(p);
    else if(cmd == 0x91)              /* [ */
      exec(p, 0x64);
    else if(cmd == 0x92)              /* : */
      exec(p, 0x65);
    else if(cmd == 0x93)              /* loop point / end */
    {
      if(!cmd_end(p)) return;
    }
    else if(cmd == 0x94)              /* master volume down */
    {
      if(g_rh_tl < 0x3F)
      {
        g_rh_tl++;
        OPNA_WRITE(0, 0x11, g_rh_tl);
      }
    }
    else if(cmd == 0x95)              /* master volume up */
    {
      if(g_rh_tl)
      {
        g_rh_tl--;
        OPNA_WRITE(0, 0x11, g_rh_tl);
      }
    }
    else if((cmd & 0xF8) == 0x88)     /* instrument volume + */
    {
      vol = g_rh_vol[i] + 1;
      if(vol & 0xE0) vol = 0x1F;
      g_rh_vol[i] = vol;
      rhythm_pan_vol(i);
    }
    else if((cmd & 0xF8) == 0x98)     /* instrument volume - */
    {
      vol = g_rh_vol[i] - 1;
      if(vol & 0xE0) vol = 0;
      g_rh_vol[i] = vol;
      rhythm_pan_vol(i);
    }
    else                              /* instrument volume */
    {
      g_rh_vol[i] = load8(p);
      rhythm_pan_vol(i);
    }
  }

  part_end(p);
}
