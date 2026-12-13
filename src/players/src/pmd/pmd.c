/*
 * PMD: Professional Music Driver (.M) player for RoboPlay - FM, SSG and Rhythm
 *
 * Plays the six FM parts (A-F), the three SSG parts (G-I) and the OPNA rhythm
 * part. Not yet done: ADPCM, software LFO, full FM3 extended mode.
 * Commands whose effect is not implemented are skipped with the right size.
 *
 */

#include <string.h>

#include "player_interface.h"
#include "pmd.h"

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
  return "PMD player V1.0 by RoboSoft"; 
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

/* =========================================================
 * Player interface: load
 *
 * Loads the specified file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char* const file_name)
{
  uint16_t bytes;
  uint32_t total = 0;

  g_timer_b = PMD_DEFAULT_TB;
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

  /* The offsets in a .M file are 16 bit */
  if(total <= 1 + PMD_HEADER_WORDS * 2 + 2 || total > 0xFFFF)
    return false;
  g_size = (uint16_t)total;

  g_current = 0xFF;

  /* The first part offset tells whether a tone table pointer follows the header */
  if(read_word(1) == PMD_HEADER_WORDS * 2)
    g_tone_pos = 0;
  else if(read_word(1) == PMD_HEADER_WORDS * 2 + 2)
    g_tone_pos = to_position(read_word(1 + PMD_HEADER_WORDS * 2));
  else
    return false;

  /* Rhythm subroutine table pointer sits right after the 11 part pointers */
  g_rhythm.table = to_position(read_word(1 + 11 * 2));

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
  uint8_t reg;
  PMD_PART *part;

  subsong;
  g_current = 0xFF;

  OPNA_WRITE(0, 0x29, 0x83);          /* enable six FM channels */
  OPNA_WRITE(0, 0x07, 0x3F);          /* SSG silent */
  OPNA_WRITE(0, 0x27, 0x00);          /* normal channel 3 mode */
  OPNA_WRITE(0, 0x22, 0x00);          /* hardware LFO off */

  /* Rhythm: key-off all, default volumes, centre pan */
  OPNA_WRITE(0, 0x10, 0xBF);          /* dump all rhythm instruments */
  OPNA_WRITE(0, 0x11, 0x3F);          /* master volume max */
  for(i = 0; i < 6; i++)
  {
    OPNA_WRITE(0, 0x18 + i, 0xC0);    /* pan centre, volume 0 (silent until set) */
    g_rhythm.vol[i] = 0;
    g_rhythm.pan[i] = 0xC0;
  }
  g_rhythm.master_vol = 0x3F;

  g_mix = 0x3F;
  g_noise = 0;
  g_noise_last = 0;
  g_tie = false;
  OPNA_WRITE(0, 0x06, 0);

  for(i = 0; i < PMD_PARTS; i++)
  {
    part = &g_parts[i];
    memset(part, 0, sizeof(PMD_PART));
    part->ssg = (i >= PMD_FM_PARTS && i < PMD_RHYTHM_INDEX);
    part->rhythm = (i == PMD_RHYTHM_INDEX);
    part->bank = (!part->ssg && !part->rhythm && i >= 3) ? 1 : 0;
    part->ch = part->ssg ? i - PMD_FM_PARTS : (part->rhythm ? 0 : (i >= 3 ? i - 3 : i));
    part->leng = 1;                   /* starts on the next tick */
    part->onkai = 0xFF;
    part->onkai_def = 0xFF;
    part->keyoff_done = 0xFF;
    part->volume = part->ssg ? 8 : 108;
    part->pan = 0xC0;
    part->psgpat = 7;                 /* tone */
    part->envf = 3;
    g_rhythm.rsp = 0;

    /* A part that starts with an end marker does not play at all.
     * Part indices 0-8 are the classic 9 parts; index 9 is the rhythm part
     * (header word 10). ADPCM (header word 9) is intentionally skipped. */
    if(i < PMD_RHYTHM_INDEX)
      part->ptr = to_position(read_word(1 + i * 2));
    else
      part->ptr = to_position(read_word(1 + 10 * 2));   /* rhythm = header slot 10 */

    if(part->ptr && read_byte(part->ptr) == 0x80)
      part->ptr = 0;

    if(part->ssg)
      OPNA_WRITE(0, 8 + part->ch, 0);
    else if(!part->rhythm)
    {
      key_off(part);
      fm_write(part, 0xB4, 0xC0);
      for(reg = 0x90; reg < 0xA0; reg += 4)   /* SSG-EG off */
        fm_write(part, reg, 0);
    }
  }

  g_timer_b = PMD_DEFAULT_TB;
  g_tempo_48 = 0;
  g_unknown_cmd = 0;
  g_unknown_arg = 0;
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
  PMD_PART *part;
  bool playing = false;

  g_current = 0xFF;                   /* don't rely on the mapping between ticks */

  for(i = 0; i < PMD_PARTS; i++)
  {
    part = &g_parts[i];
    if(!part->ptr) continue;

    /* An SSG part that has ended stays until its envelope has released */
    if(part->done)
    {
      if(soft_env(part)) ssg_volume(part);
      if((part->envf == 2 && part->penv <= -15) ||
         (part->envf == -1 && !part->e_vol) || part->envf == 3)
      {
        OPNA_WRITE(0, 8 + part->ch, 0);
        ssg_mixer(part, false);
        part->ptr = 0;
      }
      else
        playing = true;
      continue;
    }

    part->leng--;

    /* Gate time: key off when the remaining length is down to q */
    if(!part->keyoff_done && part->leng <= part->qdat)
    {
      if(part->ssg)
        ssg_keyoff(part);
      else if(part->onkai != 0xFF)
        key_off(part);
      part->keyoff_done = 0xFF;
    }

    if(!part->leng)
      step_part(part);
    else if(part->ssg && soft_env(part))
      ssg_volume(part);

    if(part->ptr) playing = true;
  }

  return playing;
}

/* =========================================================
 * Support functions
 * ========================================================= */

/* Octave and semitone of a note number, without a division */
static uint8_t split_note(uint16_t note, uint8_t *semitone)
{
  uint8_t octave = 0;

  while(note >= 12)
  {
    note -= 12;
    octave++;
  }
  *semitone = (uint8_t)note;
  return octave;
}

/* n / d with the remainder, without the C library */
static uint16_t div_rem(uint16_t n, const uint8_t d, uint8_t *rem)
{
  uint16_t r = 0;
  uint16_t q = 0;
  uint8_t i;

  for(i = 0; i < 16; i++)
  {
    r = (r << 1) | (n >> 15);
    n <<= 1;
    q <<= 1;
    if(r >= d)
    {
      r -= d;
      q |= 1;
    }
  }
  *rem = (uint8_t)r;
  return q;
}

/* =========================================================
 * Register access
 * ========================================================= */

static void fm_write(const PMD_PART *part, const uint8_t reg, const uint8_t value)
{
  OPNA_WRITE(part->bank, reg + part->ch, value);
}

static void key_off(const PMD_PART *part)
{
  OPNA_WRITE(0, 0x28, (part->bank << 2) | part->ch);
}

/* =========================================================
 * Song data access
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

/* offset is relative to file position 1, as stored in the file */
static uint16_t to_position(const uint16_t offset)
{
  return (offset < g_size - 1) ? offset + 1 : 0;
}

/* =========================================================
 * Tempo
 * ========================================================= */

static void set_timer_b(const uint8_t value)
{
  uint8_t bl = (uint8_t)(0 - value);
  uint8_t r;
  uint16_t t;

  /* T -> t */
  if(bl < 18)
    g_tempo_48 = 255;
  else
  {
    t = div_rem(0x112C, bl, &r);
    if(r >= 128) t++;
    g_tempo_48 = (uint8_t)t;
  }

  if(value != g_timer_b)
  {
    g_timer_b = value;
    g_player_interface->update_refresh_rate();
  }
}

/* t command: tempo value -> Timer B */
static void set_tempo(uint8_t tempo)
{
  uint16_t q;
  uint8_t r;
  uint8_t tb;

  if(tempo < 18) tempo = 18;
  q = div_rem(0x112C, tempo, &r);
  tb = (uint8_t)(0 - q);
  if(r >= 128) tb--;

  g_tempo_48 = tempo;
  if(tb != g_timer_b)
  {
    g_timer_b = tb;
    g_player_interface->update_refresh_rate();
  }
}

static void command_tempo(PMD_PART *part)
{
  uint8_t value = read_byte(part->ptr++);
  uint8_t arg;
  uint16_t sum;

  if(value < 251)
  {
    set_timer_b(value);
    return;
  }

  arg = read_byte(part->ptr++);
  if(value == 0xFF)                   /* t */
    set_tempo(arg);
  else if(value == 0xFE)              /* T +/- */
  {
    sum = (uint16_t)g_timer_b + (int8_t)arg;
    if((int16_t)sum < 0) sum = 0;
    if(sum > 250) sum = 250;
    set_timer_b((uint8_t)sum);
  }
  else if(value == 0xFD)              /* t +/- */
  {
    sum = (uint16_t)g_tempo_48 + (int8_t)arg;
    if((int16_t)sum < 0) sum = 0;
    if(sum > 255) sum = 255;
    set_tempo((uint8_t)sum);
  }
}

/* =========================================================
 * FM
 * ========================================================= */

static void write_carrier_tl(const PMD_PART *part, const uint8_t volume)
{
  uint8_t k;
  uint16_t tl;

  for(k = 0; k < 4; k++)
  {
    if(!(part->carrier & (1 << k))) continue;
    tl = (uint16_t)part->tl[k] + 127 - volume;
    if(tl > 127) tl = 127;
    fm_write(part, 0x40 + 4 * k, (uint8_t)tl);
  }
}

static void set_tone(PMD_PART *part, const uint8_t number)
{
  uint16_t pos = g_tone_pos;
  uint8_t k;
  uint8_t reg;
  uint8_t value;

  if(!pos) return;

  while(pos <= g_size - PMD_TONE_SIZE && read_byte(pos) != number)
    pos += PMD_TONE_SIZE;
  if(pos > g_size - PMD_TONE_SIZE) return;
  pos++;

  /* Silence the channel while the operators are changed */
  for(k = 0; k < 4; k++)
  {
    fm_write(part, 0x40 + 4 * k, 127);
    fm_write(part, 0x80 + 4 * k, 127);
  }

  part->alg = read_byte(pos + 24) & 7;
  part->carrier = carrier_mask[part->alg];
  fm_write(part, 0xB0, read_byte(pos + 24));

  for(reg = 0x30; reg < 0x90; reg += 4)
  {
    value = read_byte(pos++);
    if(reg >= 0x40 && reg < 0x50)     /* TL: kept, carriers are set with the volume */
    {
      k = (reg - 0x40) >> 2;
      part->tl[k] = value;
      if(part->carrier & (1 << k)) continue;
    }
    fm_write(part, reg, value);
  }
}

static void note_on(PMD_PART *part, const uint8_t note)
{
  int16_t total, f;
  uint16_t block;
  uint8_t vol, oct, semitone;

  vol = part->volpush ? part->volpush - 1 : part->volume;
  if(vol > 127) vol = 127;
  if((note & 0x0F) == 0x0F) { part->onkai = 0xFF; return; }

  total = (note >> 4) * 12 + (note & 0x0F) + part->shift + part->shift_def;
  if(total < 0) total = 0;
  if(total > 95) total = 95;
  oct = split_note(total, &semitone);
  part->onkai = (oct << 4) | semitone;

  write_carrier_tl(part, vol);

  f = (int16_t)fnum[semitone] + part->detune;
  block = (uint16_t)oct << 11;
  for(;;)
  {
    if(f < 0 || f < 0x26A)
    {
      if(block < 0x0800) { block = 0; if(f < 8) f = 8; break; }
      block -= 0x0800; f += 0x26A;
    }
    else if(f < 0x4D4) break;
    else
    {
      block += 0x0800;
      if(block == 0x4000) { block = 0x3800; if(f >= 0x800) f = 0x7FF; break; }
      f -= 0x26A;
    }
  }
  fm_write(part, 0xA4, (uint8_t)((block | (uint16_t)f) >> 8));
  fm_write(part, 0xA0, (uint8_t)f);
  OPNA_WRITE(0, 0x28, 0xF0 | (part->bank << 2) | part->ch);
}

/* Gate time for the note just read, cmd at part->ptr is the next command */
static void calc_q(PMD_PART *part)
{
  uint8_t q = part->qdata;

  if(read_byte(part->ptr) == 0xC1)    /* && slur */
  {
    part->ptr++;
    part->qdat = 0;
    return;
  }

  if(part->qdatb)
    q += (uint8_t)(((uint16_t)part->leng * part->qdatb) >> 8);
  part->qdat = q;
}

/* =========================================================
 * SSG
 * ========================================================= */

static void ssg_mixer(const PMD_PART *part, const bool on)
{
  const uint8_t mask = (1 << part->ch) | (8 << part->ch);

  if(on)
    g_mix = (g_mix | mask) & (uint8_t)~(mask & part->psgpat);
  else
    g_mix |= mask;
  OPNA_WRITE(0, 0x07, g_mix);
}

/* Extended envelope: one step, e_count 1 attack, 2 decay, 3 sustain, 4 release */
static void ext_env_step(PMD_PART *p)
{
  int16_t al;
  int8_t ah;

  switch(p->e_count)
  {
    case 1:
      al = p->e_arc - 1;
      if(al < 0) { if(p->e_ar) p->e_arc++; return; }
      p->e_vol += (uint8_t)(al + 1);
      if(p->e_vol < 15) { p->e_arc = (int8_t)(p->e_ar - 16); return; }
      p->e_vol = 15;
      p->e_count++;
      if(p->e_sl == 15) p->e_count++;
      return;
    case 2:
      al = p->e_drc - 1;
      if(al < 0) { if(p->e_dr) p->e_drc++; return; }
      al++;
      if(p->e_vol < al) { p->e_vol = p->e_sl; p->e_count++; return; }
      p->e_vol -= (uint8_t)al;
      if(p->e_vol < p->e_sl) { p->e_vol = p->e_sl; p->e_count++; return; }
      ah = (int8_t)(p->e_dr - 16);
      if(ah < 0) ah += ah;
      p->e_drc = ah;
      return;
    case 3:
      al = p->e_src - 1;
      if(al < 0) { if(p->e_sr) p->e_src++; return; }
      al++;
      p->e_vol = (p->e_vol < al) ? 0 : p->e_vol - (uint8_t)al;
      ah = (int8_t)(p->e_sr - 16);
      if(ah < 0) ah += ah;
      p->e_src = ah;
      return;
    default:
      al = p->e_rrc - 1;
      if(al < 0) { if(p->e_rr) p->e_rrc++; return; }
      al++;
      p->e_vol = (p->e_vol < al) ? 0 : p->e_vol - (uint8_t)al;
      p->e_rrc = (int8_t)(p->e_rr * 2 - 16);
  }
}

static bool ext_env(PMD_PART *p)
{
  uint8_t old = p->e_vol;

  if(!p->e_count) return false;
  ext_env_step(p);
  return old != p->e_vol;
}

static void env_clamp(PMD_PART *p)
{
  if(p->penv < -15 || p->penv > 14) p->penv = -15;
}

/* Software envelope, one tick. Returns true when the level changed */
static bool soft_env(PMD_PART *p)
{
  const int8_t old = p->penv;

  if(p->envf == -1) return ext_env(p);

  if(p->envf == 0)                    /* attack */
  {
    if(--p->pat == 0)
    {
      p->envf = 1;
      p->penv = (int8_t)p->pv2;
    }
  }
  else if(p->envf == 2)               /* release */
  {
    if(!p->pr2)
      p->penv = -15;
    else if(--p->pr2 == 0)
    {
      p->pr2 = p->pr2b;
      p->penv--;
      env_clamp(p);
    }
  }
  else if(p->pr1 && --p->pr1 == 0)    /* decay */
  {
    p->pr1 = p->pr1b;
    p->penv--;
    env_clamp(p);
  }

  return p->penv != old;
}

static void env_init(PMD_PART *p)
{
  int8_t v;

  if(p->envf == -1)
  {
    p->e_arc = (int8_t)(p->e_ar - 16);
    v = (int8_t)(p->e_dr - 16); if(v < 0) v += v; p->e_drc = v;
    v = (int8_t)(p->e_sr - 16); if(v < 0) v += v; p->e_src = v;
    p->e_rrc = (int8_t)(p->e_rr * 2 - 16);
    p->e_vol = p->e_al;
    p->e_count = 1;
    ext_env(p);
    return;
  }

  p->envf = 0;
  p->penv = 0;
  p->pat = p->patb;
  if(!p->pat)
  {
    p->envf = 1;                      /* no attack: straight to decay */
    p->penv = (int8_t)p->pv2;
  }
  p->pr1 = p->pr1b;
  p->pr2 = p->pr2b;
}

static void ssg_keyoff(PMD_PART *p)
{
  if(p->onkai == 0xFF) return;
  if(p->envf == -1)
    p->e_count = 4;
  else
    p->envf = 2;
}

static void ssg_volume(const PMD_PART *p)
{
  uint8_t v;
  uint8_t prod;
  int16_t d;

  if(p->envf == 3) return;
  if(p->envf == -1 && !p->e_count) return;

  v = p->volpush ? p->volpush - 1 : p->volume;
  if(v)
  {
    if(p->envf == -1)
    {
      if(!p->e_vol)
        v = 0;
      else
      {
        prod = (uint8_t)(v * (p->e_vol + 1));
        v = prod >> 4;
        if(prod & 8) v++;
      }
    }
    else
    {
      d = (int16_t)v + p->penv;
      v = (d <= 0) ? 0 : (d > 15 ? 15 : (uint8_t)d);
    }
  }
  OPNA_WRITE(0, 8 + p->ch, v);
}

static void ssg_note_on(PMD_PART *p, const uint8_t note)
{
  const bool rest = (note & 0x0F) == 0x0F;
  int16_t total;
  uint8_t oct;
  uint8_t semitone;
  int32_t period;
  int32_t m;
  uint16_t base;
  int16_t d;

  if(!rest && !g_tie)
    env_init(p);
  else
    soft_env(p);

  if(rest)
  {
    p->onkai = 0xFF;
    ssg_volume(p);
    return;
  }

  total = (note >> 4) * 12 + (note & 0x0F) + p->shift + p->shift_def;
  if(total < 0) total = 0;
  oct = split_note(total, &semitone);
  if(oct > 7) oct = 7;
  p->onkai = (oct << 4) | semitone;

  ssg_volume(p);

  /* Period: tune value shifted by the octave, rounded */
  base = psg_tune[semitone];
  if(oct)
  {
    const uint16_t shifted = base >> oct;
    base = ((base >> (oct - 1)) & 1) ? shifted + 1 : shifted;
  }
  period = base;

  if(p->extend & 1)
  {
    if(p->detune)
    {
      m = period * p->detune;
      d = (int16_t)(m >> 12);
      d += (d < 0) ? -1 : 1;
      period -= d;
    }
  }
  else
    period -= p->detune;

  if(period < 0) period = 0;
  if(period > 0xFFF) period = 0xFFF;
  OPNA_WRITE(0, p->ch * 2, (uint8_t)period);
  OPNA_WRITE(0, p->ch * 2 + 1, (uint8_t)(period >> 8));

  /* Mixer and noise */
  ssg_mixer(p, true);
  if(g_noise != g_noise_last)
  {
    OPNA_WRITE(0, 0x06, g_noise);
    g_noise_last = g_noise;
  }
}

/* =========================================================
 * Rhythm (OPNA rhythm sound source)
 * ========================================================= */

static void rhythm_write_inst(const uint8_t inst)
{
  OPNA_WRITE(0, 0x18 + inst, g_rhythm.pan[inst] | (g_rhythm.vol[inst] & 0x1F));
}

static void rhythm_note(PMD_PART *part, const uint8_t cmd, const uint8_t bb)
{
  part->leng = read_byte(part->ptr++);
  if(bb | (cmd & 0x3F))
    OPNA_WRITE(0, 0x10, bb);       /* low 8 bits of key-on / dump mask */
  part->onkai = 0;
  part->keyoff_done = 0xFF;
}

static void rhythm_call(PMD_PART *part, const uint8_t id)
{
  uint16_t pos;
  if(!g_rhythm.table || g_rhythm.rsp >= PMD_RHYTHM_STACK) return;
  pos = to_position(read_word(g_rhythm.table + id * 2));
  if(!pos) return;
  g_rhythm.rstack[g_rhythm.rsp++] = part->ptr;
  part->ptr = pos;
}

static void rhythm_return(PMD_PART *part)
{
  part->ptr = g_rhythm.rsp ? g_rhythm.rstack[--g_rhythm.rsp] : 0;
}

/* Rhythm-specific volume / pan / key-on commands that can appear in any part */
static bool rhythm_command(PMD_PART *part, const uint8_t cmd)
{
  uint8_t value, inst;

  if(cmd < 0xE8 || cmd > 0xEB) return false;
  value = read_byte(part->ptr++);
  if(cmd == 0xE8) {
    g_rhythm.master_vol = value & 0x3F;
    OPNA_WRITE(0, 0x11, g_rhythm.master_vol);
  } else if(cmd == 0xEB) {
    OPNA_WRITE(0, 0x10, value);
  } else {
    inst = value >> 5;
    if(inst < 6) {
      if(cmd == 0xE9) g_rhythm.pan[inst] = (value & 3) << 6;
      else            g_rhythm.vol[inst] = value & 0x1F;
      rhythm_write_inst(inst);
    }
  }
  return true;
}

static void play_note(PMD_PART *part, uint8_t note)
{
  part->leng = read_byte(part->ptr++);
  calc_q(part);

  /* Note 0xC is "the previous note" */
  if((note & 0x0F) == 0x0C) note = part->onkai_def;
  part->onkai_def = note;

  /* A one-note volume lasts for the next note only */
  if(part->volpush && (note & 0x0F) != 0x0F)
  {
    if(part->vp_flag) part->vp_flag = 0;
    else part->volpush = 0;
  }

  if(part->ssg)
    ssg_note_on(part, note);
  else
    note_on(part, note);

  g_tie = false;
  part->vp_flag = 0;

  /* A tie right behind the note: no key-off at the end of it */
  part->keyoff_done = (read_byte(part->ptr) == 0xFB) ? 2 : 0;
}

static void stop_part(PMD_PART *part)
{
  if(part->ssg)
  {
    /* Let the envelope finish its release, update() silences the channel */
    if(part->envf == -1) part->e_count = 4;
    else part->envf = 2;
    part->done = true;
    part->onkai = 0xFF;
    return;
  }
  if(part->rhythm)
  {
    /* Dump all rhythm instruments and end the part */
    OPNA_WRITE(0, 0x10, 0xBF);
    part->ptr = 0;
    g_rhythm.rsp = 0;
    return;
  }
  key_off(part);
  part->ptr = 0;
}

/* Run commands up to and including the next note or rest.
 * The rhythm part has a different low-byte encoding (subroutine calls and
 * key-on masks) so it is handled in its own branch. */
static void step_part(PMD_PART *part)
{
  uint16_t steps;
  uint8_t cmd;
  uint8_t value;
  uint8_t count;
  uint16_t pos;
  bool jumped = false;

  for(steps = 0; steps < PMD_MAX_STEPS; steps++)
  {
    if(!part->ptr || part->ptr >= g_size) { stop_part(part); return; }
    cmd = read_byte(part->ptr++);

    /* ---------- Rhythm part special encoding ---------- */
    if(part->rhythm)
    {
      if(cmd < 0x80)
      {
        if(g_rhythm.rsp == 0)
        {
          /* Top-level 00-7F: call rhythm subroutine */
          rhythm_call(part, cmd);
          continue;
        }
        /* Inside subroutine: 00-7F ll = rest */
        part->leng = read_byte(part->ptr++);
        part->onkai = 0xFF;
        part->keyoff_done = 0xFF;
        return;
      }
      if(cmd == 0x80)
      {
        part->onkai = 0xFF;
        if(!part->loop || jumped) { part->ptr--; stop_part(part); return; }
        jumped = true;
        part->ptr = part->loop;
        continue;
      }
      if(cmd > 0x80 && cmd <= 0xBF)
      {
        /* 80-BF bb ll: key-on mask + length (inside a subroutine) */
        value = read_byte(part->ptr++);
        rhythm_note(part, cmd, value);
        return;
      }
      if(cmd == 0xFF)
      {
        /* Return from subroutine, or end if at top level */
        rhythm_return(part);
        if(!part->ptr) return;
        continue;
      }
      /* Fall through for normal sequence commands (C0-FE) */
    }
    else
    {
      if(cmd < 0x80)
      {
        play_note(part, cmd);
        return;
      }

      if(cmd == 0x80)                   /* end of part, or back to L */
      {
        part->onkai = 0xFF;
        if(!part->loop || jumped) { part->ptr--; stop_part(part); return; }
        jumped = true;
        part->ptr = part->loop;
        continue;
      }

      if(cmd < 0xB1)                    /* not a command: PMD turns it into an end */
      {
        g_unknown_cmd = cmd;
        g_unknown_arg = 0;
        stop_part(part);
        return;
      }
    }

    /* Rhythm volume/pan/key-on commands can appear in any part */
    if(rhythm_command(part, cmd))
      continue;

    if(param_len[0xFF - cmd] != 0xFF)
    {
      part->ptr += param_len[0xFF - cmd];
      continue;
    }

    switch(cmd)
    {
      case 0xFF:                      /* @ tone (SSG: envelope numbers are expanded by the compiler) */
        if(part->ssg) part->ptr++;
        else if(!part->rhythm) set_tone(part, read_byte(part->ptr++));
        else part->ptr++;             /* rhythm: ignore @ */
        break;
      case 0xFE:                      /* q */
        part->qdata = read_byte(part->ptr++);
        break;
      case 0xFD:                      /* v */
        part->volume = read_byte(part->ptr++);
        break;
      case 0xFC:                      /* t / T */
        command_tempo(part);
        break;
      case 0xFB:                      /* & tie */
        g_tie = true;
        break;
      case 0xFA:                      /* D detune */
        part->detune = (int16_t)read_word(part->ptr);
        part->ptr += 2;
        break;
      case 0xF9:                      /* [ : clear the counter of the matching ] */
        write_byte(read_word(part->ptr) + 2, 0);
        part->ptr += 2;
        break;
      case 0xF8:                      /* ] : count, counter, start of the loop body */
        pos = part->ptr - 1;          /* position of the command */
        count = read_byte(pos + 1);
        if(count)
        {
          value = read_byte(pos + 2) + 1;
          write_byte(pos + 2, value);
          if(value == count)
          {
            part->ptr = pos + 5;
            break;
          }
        }
        part->ptr = read_word(pos + 3) + 3;
        break;
      case 0xF7:                      /* : leave the loop on its last pass */
        pos = read_word(part->ptr);
        part->ptr += 2;
        count = read_byte(pos + 1);
        if((uint8_t)(count - 1) == read_byte(pos + 2))
          part->ptr = pos + 5;
        break;
      case 0xF6:                      /* L */
        part->loop = part->ptr;
        break;
      case 0xF5:                      /* _ transpose */
        part->shift = (int8_t)read_byte(part->ptr++);
        break;
      case 0xF4:                      /* ) */
        if(part->ssg)
          part->volume = (part->volume < 15) ? part->volume + 1 : 15;
        else
          part->volume = (part->volume + 4 < 128) ? part->volume + 4 : 127;
        break;
      case 0xF3:                      /* ( */
        if(part->ssg)
          part->volume = part->volume ? part->volume - 1 : 0;
        else
          part->volume = (part->volume >= 4) ? part->volume - 4 : 0;
        break;
      case 0xF0:                      /* SSG envelope */
        if(!part->ssg) { part->ptr += 4; break; }
        part->pat = part->patb = read_byte(part->ptr++);
        part->pv2 = read_byte(part->ptr++);
        part->pr1 = part->pr1b = read_byte(part->ptr++);
        part->pr2 = part->pr2b = read_byte(part->ptr++);
        if(part->envf == -1)
        {
          part->envf = 2;
          part->penv = -15;
        }
        break;
      case 0xEE:                      /* SSG noise period */
        value = read_byte(part->ptr++);
        if(part->ssg) g_noise = value;
        break;
      case 0xED:                      /* SSG tone/noise select */
        value = read_byte(part->ptr++);
        if(part->ssg) part->psgpat = value;
        break;
      case 0xD0:                      /* relative noise period */
        value = read_byte(part->ptr++);
        if(part->ssg)
        {
          value = (uint8_t)(value + g_noise);
          if(value & 0x80) value = 0;
          g_noise = (value < 32) ? value : 31;
        }
        break;
      case 0xCD:                      /* SSG extended envelope */
        if(!part->ssg) { part->ptr += 5; break; }
        part->e_ar = read_byte(part->ptr++) & 0x1F;
        part->e_dr = read_byte(part->ptr++) & 0x1F;
        part->e_sr = read_byte(part->ptr++) & 0x1F;
        value = read_byte(part->ptr++);
        part->e_rr = value & 0x0F;
        part->e_sl = (value >> 4) ^ 0x0F;
        part->e_al = read_byte(part->ptr++) & 0x0F;
        if(part->envf != -1)
        {
          part->envf = -1;
          part->e_count = 4;
          part->e_vol = 0;
        }
        break;
      case 0xCC:                      /* extended detune */
        value = read_byte(part->ptr++);
        part->extend = (part->extend & 0xFE) | (value & 1);
        break;
      case 0xEF:                      /* y: direct register write */
        value = read_byte(part->ptr++);
        OPNA_WRITE(part->bank, value, read_byte(part->ptr++));
        break;
      case 0xEC:                      /* p pan */
        value = read_byte(part->ptr++);
        if(part->ssg) break;
        part->pan = (value & 3) << 6;
        fm_write(part, 0xB4, part->pan);
        break;
      case 0xE7:                      /* __ relative transpose */
        part->shift += (int8_t)read_byte(part->ptr++);
        break;
      case 0xE3:                      /* )n */
        value = read_byte(part->ptr++);
        part->volume = ((uint16_t)part->volume + value < (part->ssg ? 16 : 128)) ? part->volume + value : (part->ssg ? 15 : 127);
        break;
      case 0xE2:                      /* (n */
        value = read_byte(part->ptr++);
        part->volume = (part->volume >= value) ? part->volume - value : 0;
        break;
      case 0xDE:                      /* one-note volume up */
        value = read_byte(part->ptr++);
        part->volpush = (((uint16_t)part->volume + value < (part->ssg ? 16 : 128)) ? part->volume + value : (part->ssg ? 15 : 127)) + 1;
        part->vp_flag = 1;
        break;
      case 0xDD:                      /* one-note volume down */
        value = read_byte(part->ptr++);
        part->volpush = ((part->volume >= value) ? part->volume - value : 0) + 1;
        part->vp_flag = 1;
        break;
      case 0xDA:                      /* portamento: play start note, slide not applied (size) */
        value = read_byte(part->ptr);
        part->ptr += 2;
        play_note(part, value);
        return;
      case 0xD5:                      /* DD relative detune */
        part->detune += (int16_t)read_word(part->ptr);
        part->ptr += 2;
        break;
      case 0xC4:                      /* Q */
        part->qdatb = read_byte(part->ptr++);
        break;
      case 0xC0:                      /* part mask / driver settings */
        value = read_byte(part->ptr++);
        if(value >= 0xF7)
          part->ptr++;
        else if(value >= 2)
        {
          g_unknown_cmd = cmd;
          g_unknown_arg = value;
          stop_part(part);
          return;
        }
        break;
      case 0xB2:                      /* _M master transpose */
        part->shift_def = (int8_t)read_byte(part->ptr++);
        break;
      case 0xE0:                      /* hardware LFO speed -> reg 22 */
        OPNA_WRITE(0, 0x22, read_byte(part->ptr++));
        break;
      case 0xE1:                      /* hardware LFO AM/FM -> B4 low bits */
        value = read_byte(part->ptr++);
        if(!part->ssg && !part->rhythm)
        {
          part->pan = (part->pan & 0xC0) | (value & 0x37);
          fm_write(part, 0xB4, part->pan);
        }
        break;
      default:
        g_unknown_cmd = cmd;
        g_unknown_arg = read_byte(part->ptr);
        stop_part(part);
        return;
    }
  }

  /* Too many commands without a note: a loop without notes, give up on this part */
  g_unknown_cmd = 0xEE;
  g_unknown_arg = 0xEE;
  stop_part(part);
}

