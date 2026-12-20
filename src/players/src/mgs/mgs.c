/*
 * MGS: MGSDRV music format player implementation for RoboPlay
 */

#include "player_interface.h"
#include "mgs.h"
#include <string.h>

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
  return "MGS (MGSDRV) player v1.0 by RoboSoft";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
const char *get_song_title(void)
{
  return g.title[0] ? g.title : "-";
}

/* =========================================================
 * Player interface: get_song_author
 *
 * Return the author of the currently loaded song.
 * ========================================================= */
const char *get_song_author(void)
{
  return "-";
}

/* =========================================================
 * Player interface: get_song_description
 *
 * Returns the description of the currently loaded song.
 * ========================================================= */
const char *get_song_description(void)
{
  static char desc[48];
  desc[0] = 'v';
  desc[1] = g.version[0];
  desc[2] = g.version[1];
  desc[3] = g.version[2];
  desc[4] = 0;
  return desc;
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
  return 1;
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
 * Loads the specified MGS file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char *file_name)
{
  uint16_t bh_off = 0;
  uint8_t i;

  memset(&g, 0, sizeof(g));
  g.master_vol = 15;
  g.song = SONG_BASE;

  g_player_interface->file_open(file_name);
  g.song_size = g_player_interface->file_read_to_segment(0, SONG_DATA_SIZE);
  g_player_interface->file_close();

  if (g.song_size < 16)
    return false;
  if (g.song[0] != 'M' || g.song[1] != 'G' || g.song[2] != 'S')
    return false;

  parse_ascii_header(&g);

  if (!mgs_find_binary_header(g.song, g.song_size, &bh_off))
    return false;

  if (g.song[bh_off + 1] & MGS_FLAG_COMPRESSED)
  {
    if (!uncompress_song(bh_off))
    {
      g_player_interface->set_message("MGS: decompression failed");
      return false;
    }
  }

  g.text_len = bh_off;
  g.bin_header = g.song + bh_off;

  if (!mgs_parse_binary_header(&g))
  {
    g_player_interface->set_message("MGS: compressed/unsupported header");
    return false;
  }

  /* tracks 1..17 must start behind the 0x28 byte header, else nothing can play */
  uint8_t valid = 0;
  for (i = 1; i < MGS_MAX_TRACKS; ++i)
  {
    if (g.track_offset[i] <= 0x27)
      g.track_offset[i] = 0;
    else
      valid = 1;
  }
  if (!valid) {
    g_player_interface->set_message("MGS: no valid track offsets (damaged header?)");
    return false;
  }

  if (!mgs_parse_track0(&g))
  {
    g_player_interface->set_message("MGS: track0 parse error");
    return false;
  }

  g_player_interface->use_audio_type(AUDIO_TYPE_OPLL);
  g_player_interface->use_audio_type(AUDIO_TYPE_PSG);
  g_player_interface->use_audio_type(AUDIO_TYPE_SCC);

  g.has_opll = g.has_psg = g.has_scc = true;

  for (i = 1; i <= 3; ++i)
    g.tracks[i].out_ch = (mgs_channel_t)(MGS_CH_PSG0 + (i - 1));
  for (i = 4; i <= 8; ++i)
    g.tracks[i].out_ch = (mgs_channel_t)(MGS_CH_SCC0 + (i - 4));
  for (i = 9; i < MGS_MAX_TRACKS; ++i)
    g.tracks[i].out_ch = (mgs_channel_t)(MGS_CH_OPLL0 + (i - 9));

  return true;
}

/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(uint8_t subsong)
{
  uint8_t i;
  (void)subsong;

  silence_all();
  if (g.opll_rhythm)
      rhythm_init();
  preload_opll_custom();

  g.tempo = g.tempo_init;

  /* header tempo 0 (MGS < 304): the driver keeps its default of 120 */
  build_frame_table(g.tempo ? g.tempo : 120);

  g.bad_cmd = 0;
  g.active_count = 0;
  g.playing = true;

  for (i = 1; i < MGS_MAX_TRACKS; ++i)
  {
    mgs_track_t *t = &g.tracks[i];
    mgs_channel_t oc = t->out_ch;

    memset(t, 0, sizeof(*t));
    t->out_ch = oc;
    t->rhythm = g.opll_rhythm && (i == MGS_RHYTHM_TRACK);
    t->volume = 15;
    t->octave = 4;
    t->q = 8;
    t->default_len = 48;
    t->note = 0xFF;
    t->hw_env = 0xFF;
    t->psg_mode = 1;                /* tone */

    if (g.track_offset[i])
    {
      t->ptr = g.bin_header + g.track_offset[i];
      t->active = true;
      g.active_count++;
    }
  }
}

/* ========================================================
 * Player interface: update
 *
 * Advances song playback by one tick.
 * Returns true while the song is still playing, false when 
 * playback has ended.
 * ========================================================= */
bool update(void)
{
  uint8_t i, running;

  if (!g.playing)
      return false;

  for (i = 1; i < MGS_MAX_TRACKS; ++i)
      track_frame(&g.tracks[i]);

  /* song ends when every track has finished or wrapped around once */
  running = 0;
  for (i = 1; i < MGS_MAX_TRACKS; ++i)
  {
    if (g.tracks[i].active && !g.tracks[i].looped)
        running++;
  }
  g.active_count = running;
  if (running == 0)
    g.playing = false;

  return g.playing;
}

/* =========================================================
 * Support functions
 * ========================================================= */

static uint16_t note_opll_fnum(uint8_t note)
{
  return g.has_opll_tune ? g.opll_tune[note] : g_default_opll_fnum[note];
}

static uint16_t note_psg_period(uint8_t note)
{
  return g.has_psg_tune ? g.psg_tune[note] : g_default_psg_period[note];
}

/* ================================================================== */
/* Header parsing (ASCII + binary)                                     */
/* ================================================================== */

bool mgs_find_binary_header(const uint8_t *data, uint16_t size, uint16_t *out_offset)
{
  uint16_t i;

  if (size < 10)
    return false;
  if (data[0] != 'M' || data[1] != 'G' || data[2] != 'S')
    return false;

  i = 6;
  if (i + 1 < size && data[i] == 0x0D && data[i + 1] == 0x0A)
    i += 2;

  while (i < size)
  {
    if (data[i] == 0x1A)
    {
      i++;
      if (i < size && data[i] == 0x00)
      {
        *out_offset = i;
        return true;
      }
      break;
    }
    if (data[i] == 0x00 && i >= 8)
    {
      *out_offset = i;
      return true;
    }
    i++;
  }

  for (i = 8; i + 0x28 < size; ++i)
  {
    if (data[i] != 0x00)
      continue;
    {
      uint16_t off0 = (uint16_t)data[i + 4] | ((uint16_t)data[i + 5] << 8);
      if (off0 > 0 && (uint16_t)(i + off0) < size)
      {
        *out_offset = i;
        return true;
      }
    }
  }
  return false;
}

static uint16_t rd_word(const uint8_t *p)
{
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

bool mgs_parse_binary_header(mgs_player_t *p)
{
  const uint8_t *bh;
  uint16_t i;

  if (!p || !p->bin_header)
    return false;
  bh = p->bin_header;
  if (bh[0] != 0x00)
      return false;

  p->flags = bh[1];
  p->compressed  = (p->flags & MGS_FLAG_COMPRESSED) != 0;
  p->opll_rhythm = (p->flags & MGS_FLAG_OPLL_MODE) != 0;
  p->machine_id  = (uint8_t)((p->flags & MGS_FLAG_MACHINE_MASK) >> 3);

  if (p->compressed)
    return false;

  p->tempo = rd_word(bh + 2);
  p->tempo_init = p->tempo;

  for (i = 0; i < MGS_MAX_TRACKS; ++i)
  {
    uint16_t off = rd_word(bh + 4 + i * 2);
    p->track_offset[i] = off;
  }

  uint16_t bh_index = (uint16_t)(p->bin_header - p->song);
  for (i = 0; i < MGS_MAX_TRACKS; ++i)
  {
    uint16_t off = p->track_offset[i];
    if (off == 0)
      continue;
    if ((uint16_t)(bh_index + off) >= p->song_size)
      p->track_offset[i] = 0;
  }
  return true;
}

static void parse_ascii_header(mgs_player_t *p)
{
  const uint8_t *d = p->song;
  uint16_t i, t;

  p->version[0] = (char)d[3];
  p->version[1] = (char)d[4];
  p->version[2] = (char)d[5];
  p->version[3] = 0;
  if (p->version[0] == 'A')
      p->compressed = true;

  i = 8;
  if (d[6] != 0x0D || d[7] != 0x0A)
      i = 6;

  t = 0;
  while (i < p->song_size && t < sizeof(p->title) - 1) {
      uint8_t c = d[i++];
      if (c == 0x0D || c == 0x0A || c == 0x1A || c == 0x00)
          break;
      p->title[t++] = (char)c;
  }
  p->title[t] = 0;
}

/* ================================================================== */
/* Track 0 — voice / wave / envelope / tune tables                     */
/* ================================================================== */

/*
 * Track 0 command stream (from binary header + track_offset[0]):
 *
 *  00 kk dd[8]           @v  OPLL patch kk (0-31)
 *  01 nn mm              @#  copy patch nn -> mm
 *  02 kk nn ll data[ll]  @e  software envelope (nn bit7 clear)
 *  02 kk nn al ar dr sl sr rr
 *                        @r  ADSR envelope (nn bit7 set)
 *  03 kk data[32]        @s  SCC wave kk
 *  04 [ll hh] x 12       #psg_tune
 *  05 [ll hh] x 12       #opll_tune
 *  06 tt text... 00      @m  message string
 *  FF                    end of track 0
 */

bool mgs_parse_track0(mgs_player_t *p)
{
  uint8_t *ptr;
  uint8_t *end;
  uint16_t off;

  if (!p || !p->bin_header)
      return false;

  off = p->track_offset[0];
  if (off == 0)
      return true; /* no voice track — still valid */

  ptr = p->bin_header + off;
  end = p->song + p->song_size;

  while (ptr < end) {
      uint8_t cmd = *ptr++;

      if (cmd == 0xFF)
          break;

      switch (cmd) {
      case 0x00: { /* @v patch */
          if (ptr + 1 + MGS_OPLL_PATCH_SIZE > end)
              return false;
          p->patches[ptr[0] & 0x1F] = ptr + 1;
          ptr += 1 + MGS_OPLL_PATCH_SIZE;
          break;
      }
      case 0x01: { /* @# copy patch */
          uint8_t nn, mm;
          if (ptr + 2 > end)
              return false;
          nn = *ptr++;
          mm = *ptr++;
          if (nn < MGS_MAX_PATCHES && mm < MGS_MAX_PATCHES)
              p->patches[mm] = p->patches[nn];
          break;
      }
      case 0x02: { /* @e or @r envelope */
          mgs_envelope_t *e;
          uint8_t nn;
          if (ptr + 2 > end)
              return false;
          e = &p->envs[(*ptr++) & 0x1F];
          nn = *ptr++;
          e->mode = (uint8_t)((nn >> 5) & 0x03);
          e->noise_freq = (uint8_t)(nn & 0x1F);
          e->adsr_style = (nn & 0x80) != 0;
          e->data = ptr;
          if (e->adsr_style) {                    /* al ar dr sl sr rr */
              e->length = 0;
              ptr += 6;
          } else {                                /* ll, ll bytes of commands */
              if (ptr >= end)
                  return false;
              e->length = *ptr++;
              e->data = ptr;
              ptr += e->length;
          }
          if (ptr > end)
              return false;
          break;
      }
      case 0x03:                  /* @s SCC wave: kk + 32 bytes */
          if (ptr + 1 + MGS_WAVE_SIZE > end)
              return false;
          p->waves[ptr[0] & 0x1F] = ptr + 1;
          ptr += 1 + MGS_WAVE_SIZE;
          break;
      case 0x04: { /* #psg_tune — 12 words */
          uint8_t n;
          if (ptr + 24 > end)
              return false;
          for (n = 0; n < 12; ++n) {
              p->psg_tune[n] = rd_word(ptr);
              ptr += 2;
          }
          p->has_psg_tune = true;
          break;
      }
      case 0x05: { /* #opll_tune — 12 words */
          uint8_t n;
          if (ptr + 24 > end)
              return false;
          for (n = 0; n < 12; ++n) {
              p->opll_tune[n] = rd_word(ptr);
              ptr += 2;
          }
          p->has_opll_tune = true;
          break;
      }
      case 0x06: { /* @m message — skip type + NUL-terminated text */
          if (ptr >= end)
              return false;
          ptr++; /* tt */
          while (ptr < end && *ptr != 0x00)
              ptr++;
          if (ptr < end)
              ptr++; /* NUL */
          break;
      }
      default:
          /* Unknown track-0 opcode: abort parse but keep what we have */
          return true;
      }
  }
  return true;
}


/* Load OPLL custom instrument 0 from first defined patch (optional) */
static void preload_opll_custom(void)
{
  uint8_t i;
  for (i = 0; i < MGS_MAX_PATCHES; ++i)
  {
    if (g.patches[i])
    {
      uint8_t r;
      for (r = 0; r < MGS_OPLL_PATCH_SIZE; ++r)
        OPLL_WRITE(r, g.patches[i][r]);
      return;
    }
  }
}

/* ================================================================== */
/* Chip helpers                                                        */
/* ================================================================== */

/* R#7: all tone+noise off, port A = input, port B = output (MSX default) */
#define MGS_PSG_MIXER_IDLE 0xBF

/* Mode of 'En' and of an envelope header (driver table at 0x7714):
 * 0 = tone and noise off, 1 = tone, 2 = noise, 3 = tone + noise.
 * bit0 = tone enabled, bit1 = noise enabled. */

static void psg_apply_mode(uint8_t ch, uint8_t mode)
{
    uint8_t tone  = (uint8_t)(0x01 << ch);
    uint8_t noise = (uint8_t)(0x08 << ch);
    uint8_t m = (uint8_t)(g.psg_mixer | tone | noise);   /* start: both off */

    if (mode & 0x01)
        m = (uint8_t)(m & ~tone);
    if (mode & 0x02)
        m = (uint8_t)(m & ~noise);
    if (m != g.psg_mixer) {
        g.psg_mixer = m;
        PSG_1_WRITE(7, m);
    }
}

static void rhythm_write_volumes(void)
{
    uint8_t a[5], i;
    for (i = 0; i < 5; ++i)
        a[i] = (uint8_t)(15 - (g.rhythm_vol[i] & 15));
    /* rhythm_vol index: 0 BD, 1 SD, 2 TOM, 3 CYM, 4 HH */
    OPLL_WRITE(0x36, a[0]);
    OPLL_WRITE(0x37, (uint8_t)((a[4] << 4) | a[1]));    /* HH | SD  */
    OPLL_WRITE(0x38, (uint8_t)((a[2] << 4) | a[3]));    /* TOM | CYM */
}

static void rhythm_init(void)
{
    uint8_t i;
    for (i = 0; i < 5; ++i)
        g.rhythm_vol[i] = 15;
    /* standard MSX-MUSIC rhythm F-numbers / blocks for ch 7-9 */
    OPLL_WRITE(0x16, 0x20);
    OPLL_WRITE(0x17, 0x50);
    OPLL_WRITE(0x18, 0xC0);
    OPLL_WRITE(0x26, 0x05);
    OPLL_WRITE(0x27, 0x05);
    OPLL_WRITE(0x28, 0x01);
    rhythm_write_volumes();
    OPLL_WRITE(0x0E, 0x20);                 /* rhythm mode on, no drums */
}

static void silence_all(void)
{
    uint8_t i;
    g.psg_mixer = MGS_PSG_MIXER_IDLE;
    PSG_1_WRITE(7, g.psg_mixer);
    for (i = 8; i <= 10; ++i)
        PSG_1_WRITE(i, 0);
    for (i = 0; i < 9; ++i) {
        OPLL_WRITE(0x20 + i, 0x00);
        OPLL_WRITE(0x30 + i, 0x0F);
    }
    OPLL_WRITE(0x0E, 0x00);
    for (i = 0; i < 5; ++i)
        g_player_interface->set_scc_volume(i, 0);
}

static void apply_opll_patch(uint8_t patch)
{
    uint8_t i;
    if (patch >= MGS_MAX_PATCHES || !g.patches[patch])
        return;
    for (i = 0; i < MGS_OPLL_PATCH_SIZE; ++i)
        OPLL_WRITE(i, g.patches[patch][i]);
}

/* PSG/SCC volume register with a cache (so a steady envelope does not
 * generate a write every frame). last_vol feeds the release fade. */
static void set_chip_volume(mgs_track_t *t, uint8_t v)
{
    t->last_vol = v;
    if (v == t->out_vol)
        return;
    t->out_vol = v;
    if (t->out_ch <= MGS_CH_PSG2)
        PSG_1_WRITE((uint8_t)(8 + t->out_ch), v);
    else
        g_player_interface->set_scc_volume((uint8_t)(t->out_ch - MGS_CH_SCC0), v);
}

/*
 * '@n' on a PSG/SCC track attaches software envelope n (driver 0x75C4).
 * The envelope header also sets the mixer mode (0 = leave as is) and, for
 * the noise modes, the noise frequency. An undefined envelope is the
 * driver's default: tone only, no volume envelope. @r (ADSR) envelopes are
 * not implemented yet and play at constant volume.
 */
static void attach_env(mgs_track_t *t, uint8_t n)
{
    const mgs_envelope_t *e = NULL;
    uint8_t mode = 1, noise = 0;

    if (n < MGS_MAX_ENVS && g.envs[n].data) {
        e = &g.envs[n];
        mode = e->mode;
        noise = e->noise_freq;
    }
    if (t->out_ch <= MGS_CH_PSG2 && mode != 0) {
        t->psg_mode = mode;
        psg_apply_mode((uint8_t)t->out_ch, mode);
        if (mode >= 2) {
            PSG_1_WRITE(6, noise);
        }
    }
    if (e && !e->adsr_style && e->length) {
        t->env_ptr = e->data;
        t->env_len = e->length;
    } else {
        t->env_ptr = NULL;
        t->env_len = 0;
    }
    t->env_loop = 0;
}

/* new (non-slurred) note: restart the envelope, the first step runs next frame */
static void env_restart(mgs_track_t *t)
{
    t->env_pos = 0;
    t->env_wait = 1;
    t->env_slope = 0;
    t->env_vol = 0;
}

/* envelope level + track volume -> chip volume (driver 0x7014) */
static void env_output(mgs_track_t *t, uint8_t level)
{
    int16_t a;

    if (t->hw_env_on)
        return;
    a = (int16_t)level + t->volume - 15;
    if (a < 0)
        a = 0;
    set_chip_volume(t, (uint8_t)a);
}

/*
 * Per-frame sound update for PSG/SCC tracks (driver 0x73C6 / 0x6EBB),
 * run after the gate countdown and before the step countdown.
 */
static void sound_update(mgs_track_t *t)
{
    const uint8_t *e;
    uint8_t pos, len, vol, cmd;

    if (t->out_ch > MGS_CH_SCC4 || t->rhythm)
        return;

    if (t->keyed_off) {
        /* release: 'k' = frames per volume step, 0 = silent at once */
        if (t->hw_env_on || t->release == 0) {
            set_chip_volume(t, 0);
        } else if (t->rel_cnt != (uint8_t)(t->release - 1)) {
            t->rel_cnt++;
        } else {
            t->rel_cnt = 0;
            if (t->last_vol)
                set_chip_volume(t, (uint8_t)(t->last_vol - 1));
        }
        return;
    }

    e = t->env_ptr;
    if (!e)
        return;
    pos = t->env_pos;
    len = t->env_len;
    vol = t->env_vol;

    if (t->env_wait) {
        if (t->env_slope) {                         /* linear slope step */
            uint8_t acc = (uint8_t)(t->env_frac + t->env_dabs);
            uint8_t step = 0;
            while (acc >= t->env_slope) {           /* acc / slope, acc % slope */
                acc = (uint8_t)(acc - t->env_slope);
                step++;
            }
            t->env_frac = acc;
            vol = t->env_dneg ? (uint8_t)(vol - step) : (uint8_t)(vol + step);
            env_output(t, vol);
        }
        if (--t->env_wait)
            goto save;
        t->env_slope = 0;
    }

    for (;;) {
        if (pos >= len)                             /* end: hold last level */
            break;
        cmd = e[pos++];

        if (cmd >= 0xE0) {                          /* En cc : level n for cc frames */
            vol = (uint8_t)(cmd & 0x0F);
            t->env_wait = e[pos++];
            break;
        }
        if (cmd >= 0xA0) {                          /* An : mixer mode (PSG) */
            if (t->out_ch <= MGS_CH_PSG2) {
                t->psg_mode = (uint8_t)(cmd & 3);
                psg_apply_mode((uint8_t)t->out_ch, t->psg_mode);
            }
        } else if (cmd >= 0x80) {                   /* 8n/9n : noise frequency (PSG) */
            if (t->out_ch <= MGS_CH_PSG2)
                PSG_1_WRITE(6, (uint8_t)(cmd & 0x1F));
        } else if (cmd == 0x60) {                   /* ] : back to the '[' */
            pos = t->env_loop;
        } else if (cmd == 0x40) {                   /* [ */
            t->env_loop = pos;
        } else if (cmd >= 0x20) {                   /* 2n cc : slope to level n over cc frames */
            int8_t d = (int8_t)((cmd & 0x0F) - vol);
            t->env_dneg = (d < 0);
            t->env_dabs = (uint8_t)(d < 0 ? -d : d);
            t->env_wait = e[pos++];
            t->env_slope = t->env_wait;
            t->env_frac = 0;
            break;
        } else if (cmd == 0x10 || cmd == 0x12) {    /* 10 nn @ / 12 nn detune: ignored */
            pos++;
        } else if (cmd == 0x11) {                   /* 11 rr dd : y (PSG only here) */
            if (t->out_ch <= MGS_CH_PSG2)
                PSG_1_WRITE(e[pos], e[pos + 1]);
            pos += 2;
        } else {                                    /* 0n : level n for one frame */
            vol = (uint8_t)(cmd & 0x0F);
            t->env_wait = 1;
            break;
        }
    }
    env_output(t, vol);
save:
    t->env_pos = pos;
    t->env_vol = vol;
}

static void keyon_opll(mgs_track_t *t, uint8_t ch)
{
    uint8_t blk = t->octave;            /* 0..7: block = the Dn operand */
    uint16_t fnum = note_opll_fnum(t->note);
    uint8_t inst = t->patch & 0x0F;

    /* Custom instrument: load patch into OPLL regs 0-7, use instrument 0.
     * A slurred note keeps the current voice. */
    if (t->patch < MGS_MAX_PATCHES && g.patches[t->patch]) {
        if (!t->tie)
            apply_opll_patch(t->patch);
        inst = 0;
    }

    OPLL_WRITE(0x10 + ch, (uint8_t)(fnum & 0xFF));
    OPLL_WRITE(0x20 + ch, (uint8_t)(0x10 | ((blk & 7) << 1) | ((fnum >> 8) & 1)));
    OPLL_WRITE(0x30 + ch, (uint8_t)((inst << 4) | ((15 - (t->volume & 15)) & 0x0F)));
}

static void keyoff_opll(uint8_t ch)
{
    OPLL_WRITE(0x20 + ch, 0x00);
}

/* PSG/SCC period: detune is added to the table value first, then the
 * octave shift (SCC uses the same table, see the note above). */
static uint16_t tone_period(const mgs_track_t *t)
{
    uint8_t oct = t->octave;            /* note is 0..11, octave 0..7 */
    int16_t adj;
    uint16_t per;

    adj = (int16_t)note_psg_period(t->note) + t->detune;
    if (adj < 1)
        adj = 1;
    per = (uint16_t)adj;
    while (oct > 0 && per > 1) {
        per >>= 1;
        --oct;
    }
    return per;
}

/* key-on for PSG (out_ch 0..2) and SCC (3..7) tracks */
static void keyon_tone(mgs_track_t *t)
{
    uint8_t ch = (uint8_t)t->out_ch;
    uint16_t per = tone_period(t);
    bool hw = false;

    if (t->out_ch <= MGS_CH_PSG2) {
        if (per > 0x0FFF)
            per = 0x0FFF;
        psg_apply_mode(ch, t->psg_mode);
        PSG_1_WRITE((uint8_t)(ch * 2), (uint8_t)(per & 0xFF));
        PSG_1_WRITE((uint8_t)(ch * 2 + 1), (uint8_t)((per >> 8) & 0x0F));
        hw = t->hw_env_on && t->hw_env != 0xFF;
        if (hw) {
            PSG_1_WRITE((uint8_t)(8 + ch), 0x10);            /* use HW envelope */
            PSG_1_WRITE(11, (uint8_t)(t->hw_env_speed & 0xFF));
            PSG_1_WRITE(12, (uint8_t)(t->hw_env_speed >> 8));
            if (!t->tie)
                PSG_1_WRITE(13, (uint8_t)(t->hw_env & 0x0F)); /* restarts it */
            t->out_vol = 0xFF;
        }
    } else {
        ch = (uint8_t)(ch - MGS_CH_SCC0);
        if (!t->tie && t->patch < MGS_MAX_WAVES && g.waves[t->patch])
            g_player_interface->set_scc_waveform(ch, g.waves[t->patch]);
        g_player_interface->set_scc_frequency(ch, per);
    }

    if (!hw) {
        if (t->env_ptr) {
            if (!t->tie)
                env_restart(t);                 /* volume follows next frame */
        } else {
            set_chip_volume(t, (uint8_t)(t->volume & 0x0F));
        }
    }
    if (!t->tie)
        t->keyed_off = false;
}

/* OPLL rhythm: R#0E bit5 = rhythm mode, bit4..0 = BD SD TOM CYM HH
 * (same bit order as the %bsmch field in the MGS rhythm commands). */
static void rhythm_keyon(uint8_t bits)
{
    OPLL_WRITE(0x0E, 0x20);                 /* clear first so it retriggers */
    OPLL_WRITE(0x0E, (uint8_t)(0x20 | (bits & 0x1F)));
}

static void rhythm_keyoff(void)
{
    OPLL_WRITE(0x0E, 0x20);
}

static void track_keyon(mgs_track_t *t)
{
    if (t->note >= 12)
        return;
    if (t->out_ch <= MGS_CH_SCC4)
        keyon_tone(t);
    else
        keyon_opll(t, (uint8_t)(t->out_ch - MGS_CH_OPLL0));
}

static void track_keyoff(mgs_track_t *t)
{
    if (t->rhythm)
        rhythm_keyoff();
    else if (t->out_ch <= MGS_CH_SCC4) {
        t->keyed_off = true;                    /* sound_update() fades it out */
        t->rel_cnt = 0;
        if (t->release == 0 || t->hw_env_on)
            set_chip_volume(t, 0);
    } else
        keyoff_opll((uint8_t)(t->out_ch - MGS_CH_OPLL0));
}

/* ================================================================== */
/* Track command decoder                                               */
/* ================================================================== */

/*
 * Timing. MGSDRV counts note length and gate in FRAMES. A length in the
 * data is in ticks (48 per quarter note); the driver converts it through a
 * cumulative table g.ftbl[0..192] = frames elapsed after i ticks, covering
 * one 4/4 bar (192 ticks). Every track keeps its own position in that bar
 * (t->phase, 0..192), so rounding errors never accumulate.
 *
 * The table comes from the header tempo T (driver routine at 0x684B):
 *     q = 14400 / T;   ftbl[i] = (i * q + 96) / 192
 * (checked against the driver for 86 tempos), or from the 48 bytes behind a
 * 0x41 command: 192 two-bit fields, MSB first, each field = frames to add
 * (number of set bits, 0..2) for that tick.
 */
static void build_frame_table(uint16_t tempo)
{
    uint16_t q = 0, r = 14400;
    uint16_t acc;
    uint8_t  i, cum = 0;

    if (tempo < 57)   tempo = 57;           /* valid range 57..2047 */
    if (tempo > 2047) tempo = 2047;
    while (r >= tempo) {                    /* q = 14400 / tempo, <= 252 */
        r -= tempo;
        q++;
    }
    /* ftbl[i] = (i * q + 96) / 192, built incrementally (no mul/div) */
    acc = 96;
    g.ftbl[0] = 0;
    for (i = 1; i <= 192; ++i) {
        acc += q;
        while (acc >= 192) {
            acc -= 192;
            cum++;
        }
        g.ftbl[i] = cum;
    }
}

static void load_frame_table(const uint8_t *src)
{
    uint8_t i, j, v, acc = 0;
    uint8_t *d = &g.ftbl[1];

    g.ftbl[0] = 0;
    for (i = 0; i < 48; ++i) {
        v = src[i];
        for (j = 0; j < 4; ++j) {
            acc = (uint8_t)(acc + ((v >> 7) & 1) + ((v >> 6) & 1));
            v = (uint8_t)(v << 2);
            *d++ = acc;
        }
    }
}

/* ticks (1..256) -> frames, advancing this track's bar position */
static uint16_t ticks_to_frames(mgs_track_t *t, uint16_t ticks)
{
    uint16_t end = (uint16_t)(t->phase + ticks);
    uint16_t frames = 0;

    while (end > 192) {
        frames = (uint16_t)(frames + g.ftbl[192]);
        end = (uint16_t)(end - 192);
    }
    frames = (uint16_t)(frames + g.ftbl[end] - g.ftbl[t->phase]);
    t->phase = (uint8_t)end;                /* 1..192 */
    return frames;
}

/*
 * Gate (frames until key-off), 0 = no key-off before the next note.
 * Same rules as the driver (0x723E):
 *   q = 0           no key-off
 *   q = 8           FM: key-off at the end of the note, PSG/SCC: none
 *   q = 1..7        frames * q / 8, at least 1
 */
static uint16_t calc_gate(const mgs_track_t *t, uint16_t frames)
{
    uint16_t gate;

    if (t->q == 0 || t->q > 8)
        return 0;
    if (t->q == 8)
        return (t->out_ch >= MGS_CH_OPLL0) ? frames : 0;
    {   /* gate = frames * q / 8 without a multiply */
        uint16_t f8 = frames >> 3;
        uint8_t  rem = 0, i;
        gate = 0;
        for (i = t->q; i; --i) {
            gate += f8;
            rem = (uint8_t)(rem + (frames & 7));
        }
        gate += rem >> 3;
    }
    return gate ? gate : 1;
}

/*
 * Start a note (n = 0..11 C..B, 12 = rest, or the drum bits %bsmch on the
 * rhythm track) lasting 'frames' frames. 'next' is the byte after the note:
 * '&' (0x40) means the note is tied and gets no key-off.
 * Returns false when the note has no duration (very fast tempo): the
 * caller then goes on with the next command within the same frame.
 */
static bool start_note(mgs_track_t *t, uint8_t n, uint16_t frames, uint8_t next)
{
    t->step = frames;
    t->gate = (next == 0x40) ? 0 : calc_gate(t, frames);
    if (t->rhythm) {
        if (n)
            rhythm_keyon(n);
        else
            rhythm_keyoff();
    } else {
        t->note = n;
        if (n < 12)
            track_keyon(t);
        else
            track_keyoff(t);
    }
    t->tie = false;
    return frames != 0;
}

/* 'v+' / 'v-' */
static void volume_delta(mgs_track_t *t, int8_t d)
{
    int16_t v = (int16_t)t->volume + d;
    if (v < 0)  v = 0;
    if (v > 15) v = 15;
    t->volume = (uint8_t)v;
    if (!t->rhythm)
        t->hw_env_on = false;               /* v / v+ / v- end the HW envelope */
}

/* 'P' rhythm volume (45) / offset volume (47) */
static void rhythm_set_volume(uint8_t target, int16_t v, bool relative)
{
    if (target > 4)
        return;
    if (relative)
        v += g.rhythm_vol[target];
    if (v < 0)  v = 0;
    if (v > 15) v = 15;
    g.rhythm_vol[target] = (uint8_t)v;
    rhythm_write_volumes();
}

/*
 * One frame (1/60 s) of one track. Lengths are counted in frames; the
 * ticks of the data are converted by ticks_to_frames(). The command stream
 * is read through the local pointer 'p' (written back at 'out').
 *
 * Every opcode of mgs-format.md "Track 1-17 Commands" is decoded with the
 * correct operand length; a few have no effect yet and only skip operands.
 */
#define RD8()   (*p++)
#define RD16()  (p += 2, (uint16_t)p[-2] | ((uint16_t)p[-1] << 8))

static void track_frame(mgs_track_t *t)
{
    uint8_t *p;
    uint8_t guard = 255;      /* commands per frame: stops empty-loop spins */
    uint8_t cmd, n;

    if (!t->active)
        return;

    if (t->gate > 0 && --t->gate == 0)
        track_keyoff(t);
    sound_update(t);                    /* envelope / release, as the driver */
    if (t->step > 0 && --t->step > 0)
        return;

    p = t->ptr;
    while (--guard) {
        if (p >= g.song + g.song_size || (cmd = RD8()) == 0xFF) {
            if (t->loop_ptr) {          /* '$' loop point */
                p = t->loop_ptr;
                t->loop_depth = 0;
                t->looped = true;
                continue;
            }
            t->active = false;          /* end of track */
            track_keyoff(t);
            break;
        }

        /* ---- notes and rests ---- */
        n = (uint8_t)(cmd & 0x0F);
        if (cmd < 0x40 ? (t->rhythm || n <= 0x0C)
                       : (t->rhythm && cmd >= 0xA0 && cmd <= 0xBF)) {
            uint16_t len;
            uint8_t  b;
            /* 0n/1n legacy (frames), 2n/3n modern (ticks); the rhythm track
             * has xx (legacy), xx ll and A0-BF (default length) */
            if (t->rhythm ? (cmd >= 0xA0) : (cmd & 0x10)) {
                len = t->default_len;
            } else if (cmd < 0x20) {
                len = 0;                        /* legacy: sum while 0xFF */
                do {
                    b = RD8();
                    len = (uint16_t)(len + b);
                } while (b == 0xFF);
            } else {
                b = RD8();
                len = b ? b : 256;
            }
            if (cmd >= 0x20)
                len = ticks_to_frames(t, len);
            if (start_note(t, t->rhythm ? (uint8_t)(cmd & 0x1F) : n, len, *p))
                break;
            continue;
        }

        switch (cmd) {
        case 0x40:                                  /* &  tie / slur */
            t->tie = true;
            break;
        case 0x41:                                  /* tempo + frame table */
            g.tempo = RD16();
            load_frame_table(p);
            p += MGS_TEMPO_TABLE_LEN;
            break;
        case 0x42:                                  /* l  (ticks, 0 = 256) */
            n = RD8();
            t->default_len = n ? n : 256;
            break;
        case 0x43:                                  /* legacy l (16 bit, frames) */
            t->default_len = RD16();
            if (t->default_len == 0)
                t->default_len = 1;
            break;
        case 0x44:                                  /* q */
            t->q = (uint8_t)(RD8() & 0x0F);
            break;
        case 0x45:                                  /* rhythm volume %rrr-vvvv */
            n = RD8();
            if (t->rhythm)
                rhythm_set_volume((uint8_t)(n >> 5), (int16_t)(n & 0x0F), false);
            break;
        case 0x46:                                  /* v+ / v- */
            volume_delta(t, (int8_t)RD8());
            break;
        case 0x47: {                                /* rhythm offset volume %rrrvvvvv */
            int16_t d;
            n = RD8();
            d = (int16_t)(n & 0x1F);
            if (d & 0x10)
                d -= 0x20;                          /* 5-bit two's complement */
            if (t->rhythm)
                rhythm_set_volume((uint8_t)(n >> 5), d, true);
            break;
        }
        case 0x48:                                  /* k  PSG/SCC release (frames per step) */
            t->release = RD8();
            break;
        case 0x49:                                  /* @e  attach envelope (PSG/SCC) */
            n = RD8();
            if (t->out_ch <= MGS_CH_SCC4)
                attach_env(t, n);
            break;
        case 0x4A:                                  /* /  FM: key off, PSG/SCC: envelope off */
            if (t->out_ch <= MGS_CH_SCC4) {
                attach_env(t, 0xFF);                /* driver default: tone, no envelope */
            } else {
                track_keyoff(t);
                t->gate = 0;
            }
            break;
        case 0x4B:                                  /* s  HW envelope shape */
            t->hw_env = (uint8_t)(RD8() & 0x0F);
            t->hw_env_on = true;
            t->volume = 15;                         /* driver forces v15 (0x6E5B) */
            break;
        case 0x4C:                                  /* m  HW envelope speed */
            t->hw_env_speed = RD16();
            break;
        case 0x4D:                                  /* n  noise frequency */
            n = (uint8_t)(RD8() & 0x1F);
            if (t->out_ch <= MGS_CH_PSG2)
                PSG_1_WRITE(6, n);
            break;
        case 0x4E:                                  /* >  */
            if (t->octave < 7) t->octave++;
            break;
        case 0x4F:                                  /* <  */
            if (t->octave > 0) t->octave--;
            break;
        case 0x50:                                  /* \  detune, 8 bit signed */
            t->detune = (int8_t)RD8();
            break;
        case 0x51:                                  /* @\ detune PSG/SCC, 16 bit */
            t->detune = (int16_t)RD16();
            break;
        case 0x52:                                  /* p   (no effect yet) */
        case 0x53:                                  /* _   (no effect yet) */
        case 0x5A:                                  /* hf/ho, ko/kf (no effect yet) */
        case 0x5F:                                  /* @\ FM (no effect yet) */
        case 0x60:                                  /* @m  (no effect yet) */
        case 0x61:                                  /* @o  (no effect yet) */
            p += 1;
            break;
        case 0x55:                                  /* @p  (no effect yet) */
            p += 2;
            break;
        case 0x54:                                  /* h   (no effect yet) */
            p += 4;
            break;

        /* ---- loops ---- */
        case 0x57:                                  /* [ nn ll hh */
            n = RD8();
            p += 2;                                 /* offset to ']' - not needed */
            if (t->loop_depth >= MGS_LOOP_DEPTH)
                goto fail;
            t->loops[t->loop_depth].start = p;
            t->loops[t->loop_depth].count = n;      /* 0 = infinite */
            t->loop_depth++;
            break;

        case 0x58: {                                /* | ll hh : exit on last pass */
            /* Offsets are relative to the address of the operand's high
             * byte (checked on MGSC output): the target is the ']' itself,
             * which then drops the loop (count 1 -> 0). */
            uint16_t off = RD16();
            if (t->loop_depth &&
                t->loops[t->loop_depth - 1].count == 1)
                p += (uint16_t)(off - 1);
            break;
        }

        case 0x59: {                                /* ] 00 ll hh */
            mgs_loop_t *lp;
            p += 3;                                 /* 00 + offset: start is on the stack */
            if (t->loop_depth == 0)
                break;                              /* unbalanced: ignore */
            lp = &t->loops[t->loop_depth - 1];
            if (lp->count == 0) {                   /* infinite */
                if (t->loop_depth == 1)
                    t->looped = true;
                p = lp->start;
            } else if (--lp->count > 0) {
                p = lp->start;
            } else {
                t->loop_depth--;
            }
            break;
        }

        case 0x5B:                                  /* sf / so */
            t->hw_env_on = (RD8() != 0);
            break;
        case 0x5C: {                                /* y  raw register write */
            uint8_t reg = RD8();
            uint8_t val = RD8();
            if (t->out_ch <= MGS_CH_PSG2) {
                if (reg == 7)
                    g.psg_mixer = val;
                PSG_1_WRITE(reg, val);
            } else if (t->out_ch >= MGS_CH_OPLL0) {
                OPLL_WRITE(reg, val);
            }
            break;
        }
        case 0x5D:                                  /* $  loop point */
            t->loop_ptr = p;
            break;
        case 0x63:                                  /* @f  (no operand) */
        case 0x64:                                  /* hi  (no operand) */
            break;

        default:
            if (cmd >= 0x80 && cmd <= 0xBF) {       /* @  0..31 */
                t->patch = (uint8_t)(cmd & 0x1F);
                if (t->out_ch >= MGS_CH_OPLL0 && !t->rhythm)
                    apply_opll_patch(t->patch);     /* FM instrument */
                else if (t->out_ch <= MGS_CH_SCC4)
                    attach_env(t, t->patch);        /* PSG/SCC envelope (+ SCC wave) */
            } else if ((cmd & 0xF0) == 0xC0) {      /* v */
                t->volume = (uint8_t)(cmd & 0x0F);
                if (!t->rhythm)
                    t->hw_env_on = false;
            } else if ((cmd & 0xF0) == 0xD0) {      /* o  (n = octave-1) */
                t->octave = (uint8_t)(n > 7 ? 7 : n);
            } else if ((cmd & 0xF0) == 0xE0) {      /* /  PSG mode 0..3 */
                t->psg_mode = (uint8_t)(cmd & 0x03);
                if (t->out_ch <= MGS_CH_PSG2)
                    psg_apply_mode((uint8_t)t->out_ch, t->psg_mode);
            } else {
        fail:                                       /* unknown opcode / loop overflow */
                g.bad_cmd = cmd;
                t->active = false;
                track_keyoff(t);
                break;
            }
            break;
        }
        if (!t->active)
            break;
    }
    t->ptr = p;
}

/* ================================================================== */
/* Compressed songs (version "Axx", flag bit 7 of the binary header)   */
/* ================================================================== */

/*
 * The data behind "00 flags len16" is an LZEXE-like stream that expands to
 * the rest of the binary header (tempo, track offsets) and the tracks.
 * Info bits are read MSB first from bytes interleaved with the data:
 *   1                 literal byte
 *   01 ll hh [nn]     copy, distance 0x2000 - (hh&1F)<<8|ll,
 *                     length (hh>>5)+2, or nn+2 when hh>>5 = 0 (nn=0: end)
 *   00 s s ll         copy length ss+2, distance 0x100 - ll
 *
 * The compressed bytes are first moved to the top of the song buffer so
 * the output can grow upwards in place; it must not catch up with them.
 */
static uint8_t *u_rp;                   /* read pointer into the packed data */
static uint8_t u_bits, u_info;          /* info-bit reader state */

static uint8_t infobit(void)
{
  uint8_t r = (uint8_t)(u_info >> 7);

  u_info = (uint8_t)(u_info << 1);
  if (--u_bits == 0)
  {
    u_bits = 8;
    u_info = *u_rp++;
  }
  return r;
}

static bool uncompress_song(uint16_t bh_off)
{
  uint8_t *buf = g.song;
  uint8_t *lim = buf + SONG_DATA_SIZE;
  uint8_t *wp, *src;
  uint16_t clen, dist, size;
  uint8_t  ll, hh;

  if (g.song_size <= (uint16_t)(bh_off + 4))
      return false;
  clen = (uint16_t)(g.song_size - bh_off - 4);   /* skip marker, flags, length */
  u_rp = lim - clen;
  memmove(u_rp, buf + bh_off + 4, clen);
  wp = buf + bh_off + 2;                      /* output starts at the tempo word */
  u_bits = 1;
  u_info = 0;
  infobit();                                  /* first fetch */

  for (;;)
  {
    if (wp >= u_rp || u_rp >= lim)
        return false;                       /* out of space / data */
    if (infobit()) {                        /* 1: literal */
      *wp++ = *u_rp++;
      continue;
    }
    if (infobit()) {                        /* 01: long copy */
      ll = *u_rp++;
      hh = *u_rp++;
      size = hh >> 5;
      if (size == 0)
      {
        size = *u_rp++;
        if (size == 0)
          break;                            /* end of data */
      }
      dist = 0x2000 - ((((uint16_t)hh & 0x1F) << 8) | ll);
    } else {                                /* 00: short copy */
        size = infobit() << 1;
        size |= infobit();
        dist = 0x100 - *u_rp++;
    }
    size += 2;
    src = wp - dist;
    if (src < buf || wp + size > u_rp)
      return false;
    while (size--)
      *wp++ = *src++;
  }

  g.song_size = (uint16_t)(wp - buf);
  buf[bh_off + 1] &= 0x7F;                    /* now a plain MGS file */
  buf[3] = '3';
  return true;
}

