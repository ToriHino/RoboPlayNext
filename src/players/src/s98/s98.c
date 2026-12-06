/*
 * S98: S98 (v0-v3) register log player implementation for RoboPlay
 *
 * Supported devices: PSG (AY, up to 2), OPM, OPLL, OPL, OPL2 (up to 2), OPL3,
 * OPN and OPNA (one chip, played on the OPNA; an OPN log is a subset of it).
 * OPN2 is listed in the description but not played; DCSG is skipped.
 *
 * v0-v2 files have no device table and are OPN-family only, so they are
 * played as a single OPNA.
 */

#include <string.h>

#include "player_interface.h"
#include "s98.h"

/* =========================================================
 * Tag helper
 * ========================================================= */

/* Copy the value of "<key>=" (at the start of a line in tag) into dest.
 * Only plain ASCII is kept, everything else becomes '?'. */
static void get_tag_value(const char *tag, const char *key, char *dest)
{
  const char *p = tag;
  const size_t key_len = strlen(key);
  uint8_t i;

  dest[0] = 0;

  while(*p)
  {
    if(strncmp(p, key, key_len) == 0 && p[key_len] == '=')
    {
      p += key_len + 1;
      for(i = 0; i < S98_TEXT_SIZE - 1 && *p && *p != '\n' && *p != '\r'; i++, p++)
        dest[i] = (*p >= 0x20 && *p < 0x7F) ? *p : '?';
      dest[i] = 0;
      return;
    }

    /* skip to next line */
    while(*p && *p != '\n') p++;
    if(*p) p++;
  }
}

/* =========================================================
 * Player interface: get_player_info
 * ========================================================= */
const char* get_player_info(void)
{
  return "S98 register log player V1.0 by RoboSoft";
}

/* =========================================================
 * Player interface: get_song_title
 * ========================================================= */
const char* get_song_title(void)
{
  return g_title[0] ? g_title : "-";
}

/* =========================================================
 * Player interface: get_song_author
 * ========================================================= */
const char* get_song_author(void)
{
  return g_author[0] ? g_author : "-";
}

/* =========================================================
 * Player interface: get_song_description
 * ========================================================= */
const char* get_song_description(void)
{
  return g_description;
}

/* =========================================================
 * Player interface: get_subsongs
 * ========================================================= */
uint8_t get_subsongs(void)
{
  return 0;
}

/* =========================================================
 * Player interface: get_refresh_rate
 *
 * One update() call is one S98 tick, so the refresh rate is
 * the tick rate (default 100 Hz).
 * ========================================================= */
float get_refresh_rate(void)
{
  return g_refresh_rate;
}

/* =========================================================
 * Player interface: load
 * ========================================================= */
bool load(const char* const file_name)
{
  S98_DEVICE device;
  char tag[S98_TAG_SIZE];
  uint8_t scratch[32];
  uint32_t consumed;
  uint32_t data_size;
  bool has_tag;
  bool legacy;
  uint8_t title_len = 0;
  bool title_done = false;
  uint8_t k;
  bool has_opn = false;
  bool has_opn2 = false;
  bool has_opna = false;
  uint32_t i;
  uint8_t target;

  g_refresh_rate = 100.0f;
  g_title[0] = 0;
  g_author[0] = 0;
  g_description[0] = 0;

  g_player_interface->file_open(file_name);
  g_player_interface->file_read(&g_s98_header, sizeof(S98_HEADER));

  if(memcmp(g_s98_header.magic, S98_HEADER_ID, 3) ||
     g_s98_header.magic[3] < S98_VERSION_0 || g_s98_header.magic[3] > S98_VERSION_3)
  {
    g_player_interface->file_close();
    return false;
  }

  /* v0-v2 have no device table (OPN family only) */
  legacy = (g_s98_header.magic[3] < S98_VERSION_3);

  /* Compressed files and files without a command stream are not supported */
  if(g_s98_header.compress || g_s98_header.dumpOffset < sizeof(S98_HEADER))
  {
    g_player_interface->file_close();
    return false;
  }

  if(legacy)
  {
    /* Offset 0x1C is not a device count here; the timer is in ms (v0/v1 have no denominator) */
    g_s98_header.deviceCount = 0;
    if(g_s98_header.magic[3] < '2')
      g_s98_header.timerDenominator = 1000;
  }

  if(!g_s98_header.timerNumerator)   g_s98_header.timerNumerator = 10;
  if(!g_s98_header.timerDenominator) g_s98_header.timerDenominator = 1000;
  g_refresh_rate = (float)g_s98_header.timerDenominator / (float)g_s98_header.timerNumerator;

  /* Device table */
  memset(g_device_target, S98_TARGET_NONE, sizeof(g_device_target));
  g_device_count = 0;
  g_opl_count = 0;
  g_has_opl3 = false;
  g_psg_count = 0;
  g_has_opm = false;
  g_has_opll = false;

  if(g_s98_header.deviceCount == 0)
  {
    /* v0-v2, or v3 with a count of 0: a single OPN/OPNA, played on the OPNA */
    g_device_count = 1;
    g_device_target[0] = S98_TARGET_OPNA;
    has_opna = true;
  }

  for(i = 0; i < g_s98_header.deviceCount; i++)
  {
    g_player_interface->file_read(&device, sizeof(S98_DEVICE));

    if(i >= S98_MAX_DEVICES) continue;
    g_device_count = (uint8_t)(i + 1);
    target = S98_TARGET_NONE;

    switch(device.type)
    {
      case S98_DEV_PSG:
        if(g_psg_count < 2)
          target = (g_psg_count++ == 0) ? S98_TARGET_PSG_1 : S98_TARGET_PSG_2;
        break;
      case S98_DEV_OPN:
        /* Only one OPN/OPNA chip; an OPN log is a subset of the OPNA registers */
        if(!has_opn && !has_opna) { target = S98_TARGET_OPNA; has_opn = true; }
        break;
      case S98_DEV_OPN2:
        has_opn2 = true;
        break;
      case S98_DEV_OPNA:
        if(!has_opn && !has_opna) { target = S98_TARGET_OPNA; has_opna = true; }
        break;
      case S98_DEV_OPM:
        if(!g_has_opm) { target = S98_TARGET_OPM; g_has_opm = true; }
        break;
      case S98_DEV_OPLL:
        if(!g_has_opll) { target = S98_TARGET_OPLL; g_has_opll = true; }
        break;
      case S98_DEV_OPL:
      case S98_DEV_OPL2:
        if(!g_has_opl3 && g_opl_count < 2)
          target = (g_opl_count++ == 0) ? S98_TARGET_OPL_1 : S98_TARGET_OPL_2;
        break;
      case S98_DEV_OPL3:
        if(g_opl_count == 0) { target = S98_TARGET_OPL3; g_opl_count = 2; g_has_opl3 = true; }
        break;
      default:
        break;
    }

    g_device_target[i] = target;
  }

  /* Files without any device we know about are rejected (OPN2 only files are listed but silent) */
  if(!g_psg_count && !g_has_opm && !g_has_opll && !g_opl_count &&
     !has_opn && !has_opn2 && !has_opna)
  {
    g_player_interface->file_close();
    return false;
  }

  /* Skip anything between the device table and the command stream */
  consumed = sizeof(S98_HEADER) + g_s98_header.deviceCount * sizeof(S98_DEVICE);
  while(consumed < g_s98_header.dumpOffset)
  {
    uint32_t gap = g_s98_header.dumpOffset - consumed;
    if(gap > sizeof(scratch)) gap = sizeof(scratch);
    g_player_interface->file_read(scratch, (uint16_t)gap);

    /* v0-v2: the song name is a NUL terminated string at the tag offset, ASCII only */
    if(legacy && !title_done && g_s98_header.tagOffset)
    {
      for(k = 0; k < gap; k++)
      {
        if(consumed + k < g_s98_header.tagOffset) continue;
        if(!scratch[k]) { title_done = true; break; }
        if(scratch[k] >= 0x20 && scratch[k] < 0x7F && title_len < S98_TEXT_SIZE - 1)
          g_title[title_len++] = scratch[k];
      }
      g_title[title_len] = 0;
    }

    consumed += gap;
  }

  /* Command stream ends at the tag, or at the end of the file when there is no tag */
  has_tag = (g_s98_header.tagOffset > g_s98_header.dumpOffset);
  data_size = has_tag ? g_s98_header.tagOffset - g_s98_header.dumpOffset : 0xFFFFFFFF;

  g_s98_size = 0;
  g_segment_index = 0;
  g_segment_count = 1;
  g_segment_list[g_segment_index++] = g_player_interface->memory_get_initial_segment();

  while(data_size > 0)
  {
    /* Segments are always filled completely, so every read starts at offset 0 */
    const uint16_t request = (data_size < SONG_DATA_SIZE) ? (uint16_t)data_size : SONG_DATA_SIZE;
    const uint16_t bytes_read = g_player_interface->file_read_to_segment(0, request);

    data_size -= bytes_read;
    g_s98_size += bytes_read;

    /* Short read: end of file (or truncated file) */
    if(bytes_read < request) break;

    if(bytes_read == SONG_DATA_SIZE)
    {
      g_segment_list[g_segment_index] = g_player_interface->memory_allocate_segment();
      g_player_interface->memory_activate_segment(g_segment_list[g_segment_index++]);
      g_segment_count++;
    }
  }

  /* v3 tag: the file position is right behind the command stream */
  if(has_tag && !legacy)
  {
    memset(tag, 0, sizeof(tag));
    g_player_interface->file_read(tag, S98_TAG_SIZE - 1);
    get_tag_value(tag, "title", g_title);
    get_tag_value(tag, "artist", g_author);
  }

  g_player_interface->file_close();

  if(!g_s98_size)
    return false;

  /* Loop position, relative to the command stream */
  g_has_loop = (g_s98_header.loopOffset >= g_s98_header.dumpOffset) &&
               (g_s98_header.loopOffset - g_s98_header.dumpOffset < g_s98_size);
  g_loop_index = g_has_loop ? g_s98_header.loopOffset - g_s98_header.dumpOffset : 0;

  /* Description and audio type */
  strcpy(g_description, "S98 v");
  g_description[5] = g_s98_header.magic[3];
  g_description[6] = 0;
  strcat(g_description, " capture:");

  if(has_opna)
  {
    strcat(g_description, " OPNA");
    g_player_interface->use_audio_type(AUDIO_TYPE_OPNA);
  }
  else if(has_opn)
  {
    strcat(g_description, " OPN");
    g_player_interface->use_audio_type(AUDIO_TYPE_OPNA);
  }

  if(g_has_opm)
  {
    strcat(g_description, " OPM");
    g_player_interface->use_audio_type(AUDIO_TYPE_OPM);
  }

  if(g_has_opll)
  {
    strcat(g_description, " OPLL");
    g_player_interface->use_audio_type(AUDIO_TYPE_OPLL);
  }

  if(g_psg_count == 2)
  {
    strcat(g_description, " 2xPSG");
    g_player_interface->use_audio_type(AUDIO_TYPE_PSG_DUAL);
  }
  else if(g_psg_count == 1)
  {
    strcat(g_description, " PSG");
    g_player_interface->use_audio_type(AUDIO_TYPE_PSG);
  }

  if(g_has_opl3)
  {
    strcat(g_description, " OPL3");
    g_player_interface->use_audio_type(AUDIO_TYPE_OPL3);
  }
  else if(g_opl_count == 2)
  {
    strcat(g_description, " 2xOPL2");
    g_player_interface->use_audio_type(AUDIO_TYPE_OPL2_DUAL);
  }
  else if(g_opl_count == 1)
  {
    strcat(g_description, " OPL2");
    g_player_interface->use_audio_type(AUDIO_TYPE_OPL2);
  }

  /* Listed but not played */
  if(has_opn2) strcat(g_description, " OPN2");

  return true;
}

/* =========================================================
 * Player interface: rewind
 * ========================================================= */
void rewind(const uint8_t subsong)
{
  /* No subsongs in this format */
  subsong;

  /* The tick rate depends on the loaded file */
  g_player_interface->update_refresh_rate();

  g_segment_index = 0;
  g_player_interface->memory_activate_segment(g_segment_list[g_segment_index]);
  g_song_data = SONG_BASE;

  g_wait_ticks = 0;
  g_index_pointer = 0;
  g_loop_guard = false;
}

/* =========================================================
 * Support: jump to the loop point, returns false when the song ends
 * ========================================================= */
static bool s98_restart(void)
{
  /* No loop, or a loop without any wait in it: end the song */
  if(!g_has_loop || g_loop_guard)
    return false;

  g_loop_guard = true;
  g_index_pointer = g_loop_index;

  g_song_data = SONG_BASE;
  g_song_data += (g_index_pointer % SONG_DATA_SIZE);
  g_segment_index = g_index_pointer / SONG_DATA_SIZE;
  g_player_interface->memory_activate_segment(g_segment_list[g_segment_index]);

  return true;
}

/* =========================================================
 * Support: route one register write
 * ========================================================= */
static void s98_write(uint8_t device, uint8_t port, uint8_t reg, uint8_t val)
{
  if(device >= g_device_count)
    return;

  switch(g_device_target[device])
  {
    case S98_TARGET_PSG_1:
      PSG_1_WRITE(reg, val);
      break;
    case S98_TARGET_PSG_2:
      PSG_2_WRITE(reg, val);
      break;
    case S98_TARGET_OPM:
      if(reg != 0x14)
        OPM_WRITE(reg, val);
      break;
    case S98_TARGET_OPLL:
      OPLL_WRITE(reg, val);
      break;
    case S98_TARGET_OPL_1:
      if(reg != 2 && reg != 3 && reg != 4)
        OPL_1_WRITE(reg, val);
      break;
    case S98_TARGET_OPL_2:
      if(reg != 2 && reg != 3 && reg != 4)
        OPL_2_WRITE(reg, val);
      break;
    case S98_TARGET_OPL3:
      /* Port 1 is not filtered: register 4 there is the 4-operator enable */
      if(port == 0)
      {
        if(reg != 2 && reg != 3 && reg != 4)
          OPL_1_WRITE(reg, val);
      }
      else
        OPL_2_WRITE(reg, val);
      break;
    // case S98_TARGET_OPNA:
    //   /* Port = OPNA bank. The SSG (registers 0x00-0x0F) lives in bank 0 */
    //   if(port == 0)
    //   {
    //     /* Keep captured timers and IRQs from running on the host */
    //     if(reg >= 0x24 && reg <= 0x26)      /* timer A/B values */
    //       break;
    //     if(reg == 0x27)      val &= 0xC0;   /* keep channel 3 mode, drop timer control */
    //     else if(reg == 0x29) val &= 0x80;   /* keep OPNA mode, drop IRQ enables */
    //   }
    //   OPNA_WRITE(port, reg, val);
    //   break;
    default:
      break;
  }
}

/* ========================================================
 * Player interface: update
 *
 * Advances song playback by one S98 tick.
 * Returns true while the song is still playing, false when
 * playback has ended.
 * ========================================================= */
bool update(void)
{
  uint8_t cmd;
  uint8_t reg;
  uint8_t val;

  if(g_wait_ticks)
  {
    g_wait_ticks--;
    return true;
  }

  for(;;)
  {
    if(g_index_pointer >= g_s98_size)
    {
      if(!s98_restart())
        return false;
      continue;
    }

    cmd = get_s98_data();

    if(cmd == CMD_SYNC)
    {
      g_loop_guard = false;
      return true;
    }
    else if(cmd == CMD_NSYNC)
    {
      /* Waits <n+2> ticks, this tick is the first of them */
      uint32_t n = 0;
      uint8_t shift = 0;
      uint8_t b;
      do
      {
        b = get_s98_data();
        n |= (uint32_t)(b & 0x7F) << shift;
        shift += 7;
      } while((b & 0x80) && shift < 28);

      g_wait_ticks = n + 1;
      g_loop_guard = false;
      return true;
    }
    else if(cmd == CMD_END)
    {
      if(!s98_restart())
        return false;
    }
    else
    {
      /* Register write: command = device * 2 + port */
      reg = get_s98_data();
      val = get_s98_data();
      s98_write(cmd >> 1, cmd & 1, reg, val);
    }
  }
}

/* =========================================================
 * Support functions
 * ========================================================= */

uint8_t get_s98_data(void)
{
  uint8_t data = *g_song_data++;
  if(g_song_data == (void*)(SONG_BASE_ADDRESS + SONG_DATA_SIZE))
  {
    g_song_data = SONG_BASE;
    if((uint8_t)(g_segment_index + 1) < g_segment_count)
      g_player_interface->memory_activate_segment(g_segment_list[++g_segment_index]);
  }

  g_index_pointer++;

  return data;
}