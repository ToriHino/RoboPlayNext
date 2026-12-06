/*
 * VGM: Video Game Music player implementation for RoboPlay
 */

#include <string.h>

#include "player_interface.h"
#include "vgm.h"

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
  return "Video Game Music (VGM) player V1.2 by RoboSoft";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
const char* get_song_title(void)
{
  return g_title;
}

/* =========================================================
 * Player interface: get_song_author
 *
 * Return the author of the currently loaded song.
 * ========================================================= */
const char* get_song_author(void)
{
  return g_author;
}

/* =========================================================
 * Player interface: get_song_description
 *
 * Return an additional description of the currently loaded song.
 * ========================================================= */
const char* get_song_description(void)
{
  static const char* const deviceDescriptions[VGM_DEVICE_ID_CARD] =
  {
    "YM3526 OPL capture",
    "Y8950 MSX-AUDIO capture",
    "YM3812 OPL2 capture",
    "YM3812 OPL2 Dual capture",
    "YMF262 OPL3 capture",
    "YMF278B OPL4 capture",
    "YM2151 OPM capture",
    "K051649 SCC capture",
    "AY8910 PSG capture",
    "AY8930 EPSG capture",
    "SAA1099 capture",
    "YM2413 OPLL capture",
    "YM2203 OPN capture",
    "YM2608 OPNA capture"
  };

  return (g_device_type < VGM_DEVICE_ID_CARD) ? deviceDescriptions[g_device_type] : "-";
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
    return VGM_REPLAY_FREQ;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified VGM file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char* const file_name)
{
  uint16_t bytes_read;
  uint16_t segment_count = 0;
  uint32_t data_abs;
  uint32_t end_abs;
  uint32_t loop_abs;
  uint32_t remaining;
  uint32_t loaded = 0;

  memset(&g_vgm_header, 0, sizeof(VGM_HEADER));
  memset(g_title, 0, sizeof(g_title));
  memset(g_author, 0, sizeof(g_author));
  g_title[0] = '-';
  g_author[0] = '-';
  g_loop_enabled = false;

  g_player_interface->file_open(file_name);

  /* A file may be shorter than our header struct; the rest stays zero */
  bytes_read = g_player_interface->file_read(&g_vgm_header, sizeof(VGM_HEADER));

  if(bytes_read < VGM_HEADER_MIN ||
     memcmp(&g_vgm_header.vgmIdent, VGM_HEADER_ID, 4) != 0 ||
     g_vgm_header.version < VGM_MIN_VERSION)
  {
    g_player_interface->file_close();
    return false;
  }

  /* All header offsets are relative to the position of the field itself */
  data_abs = g_vgm_header.vgmDataOffset ? (uint32_t)OFFSET_DATA + g_vgm_header.vgmDataOffset : VGM_DATA_DEFAULT;
  if(data_abs < VGM_DATA_DEFAULT)
  {
    g_player_interface->file_close();
    return false;
  }

  /* Fields beyond the real header are song data, not clocks */
  if(data_abs < sizeof(VGM_HEADER))
    memset((uint8_t*)&g_vgm_header + data_abs, 0, sizeof(VGM_HEADER) - (size_t)data_abs);

  if(!detect_device())
  {
    g_player_interface->file_close();
    return false;
  }

  end_abs = (g_vgm_header.gd3Offset > 0) ? (uint32_t)OFFSET_GD3 + g_vgm_header.gd3Offset
                                         : (uint32_t)OFFSET_EOF + g_vgm_header.eofOffset;
  if(end_abs <= data_abs)
  {
    g_player_interface->file_close();
    return false;
  }

  /* The audio hardware has to be claimed before OPL4 RAM can be written */
  use_audio_types();

  /* OPL4 RAM and YM2608 ADPCM blocks are uploaded once, here, and are not kept in memory */
  if(g_device_type == VGM_DEVICE_ID_YMF278B || g_device_type == VGM_DEVICE_ID_YM2608)
    data_abs = upload_data_blocks(data_abs, end_abs);

  g_vgm_size = end_abs - data_abs;

  g_player_interface->file_seek((int32_t)data_abs, FILE_SEEK_START);

  remaining = g_vgm_size;
  while(remaining > 0)
  {
    uint8_t  segment;
    uint16_t request;
    uint16_t got;

    if(segment_count == 0)
    {
      segment = g_player_interface->memory_get_initial_segment();
    }
    else
    {
      if(segment_count >= VGM_MAX_SEGMENTS)
      {
        g_player_interface->file_close();
        return false;
      }

      segment = g_player_interface->memory_allocate_segment();
      if(segment == VGM_NO_SEGMENT)
      {
        g_player_interface->file_close();
        return false;
      }
    }

    g_segment_list[segment_count++] = segment;
    g_player_interface->memory_activate_segment(segment);

    /* Segments are always filled completely, so every read starts at offset 0 */
    request = (remaining < SONG_DATA_SIZE) ? (uint16_t)remaining : SONG_DATA_SIZE;
    got = g_player_interface->file_read_to_segment(0, request);

    loaded += got;
    remaining -= got;

    /* Short read: truncated file, stop instead of looping forever */
    if(got < request) break;
  }

  if(loaded == 0)
  {
    g_player_interface->file_close();
    return false;
  }

  /* Use what was really loaded, not what the header claims */
  g_vgm_size = loaded;
  g_last_segment = (uint8_t)((g_vgm_size - 1) / SONG_DATA_SIZE);
  g_end_ptr = SONG_BASE;
  g_end_ptr += (uint16_t)(g_vgm_size - (uint32_t)g_last_segment * SONG_DATA_SIZE);

  if(g_vgm_header.loopOffset > 0)
  {
    loop_abs = (uint32_t)OFFSET_LOOP + g_vgm_header.loopOffset;
    if(loop_abs >= data_abs && (loop_abs - data_abs) < g_vgm_size)
    {
      g_loop_index = loop_abs - data_abs;
      g_loop_enabled = true;
    }
  }

  if(g_vgm_header.gd3Offset > 0)
    read_gd3((uint32_t)OFFSET_GD3 + g_vgm_header.gd3Offset);

  g_player_interface->file_close();

  return true;
}

/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(const uint8_t subsong)
{
  /* No subsongs in this format */
  (void)subsong;

  seek_data(0);

  g_delay_counter = 0;
  g_wrap_pending = false;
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
  /* g_delay_counter is the number of samples until the next command, relative to
   * the start of this tick. Waits accumulate, so the remainder of a wait that is
   * not a multiple of VGM_STEP_VALUE carries over instead of being lost. */
  while(g_delay_counter < VGM_STEP_VALUE)
  {
    uint8_t  cmd;
    uint8_t  port;
    uint8_t  reg;
    uint8_t  val;
    uint16_t wait;

    if(at_end() && !restart_or_stop())
      return false;

    cmd = get_vgm_data();
    switch(cmd)
    {
      case CMD_OPL:
      case CMD_OPL1:
      case CMD_OPL2:
      case CMD_OPL3_PORT0:
        reg = get_vgm_data();
        val = get_vgm_data();
        if(!IS_OPL_TIMER_REG(reg))
          opl_write(0, reg, val);
        break;
      case CMD_OPL2_2ND:
        reg = get_vgm_data();
        val = get_vgm_data();
        if(!IS_OPL_TIMER_REG(reg))
          opl_write(1, reg, val);
        break;
      case CMD_OPL3_PORT1:
        /* Second register set: 0x104 is the 4-op enable, so no filtering here */
        reg = get_vgm_data();
        val = get_vgm_data();
        opl_write(1, reg, val);
        break;
      case CMD_OPL4:
        port = get_vgm_data();
        reg = get_vgm_data();
        val = get_vgm_data();
        if(port == 0)
        {
          if(!IS_OPL_TIMER_REG(reg))
            opl_write(0, reg, val);
        }
        else if(port == 1)
        {
          opl_write(1, reg, val);
        }
        else if(port == 2)
        {
          OPL_WAVE_WRITE(reg, val);
        }
        break;
      case CMD_OPLL:
        reg = get_vgm_data();
        val = get_vgm_data();
        if(IS_OPLL_REG(reg))            /* skips the test register and anything beyond 0x38 */
          OPLL_WRITE(reg, val);
        break;
      case CMD_OPM:
        reg = get_vgm_data();
        val = get_vgm_data();
        if(reg != 0x14)
          OPM_WRITE(reg, val);
        break;
      case CMD_OPN:
      case CMD_OPNA_PORT0:
      case CMD_OPNA_PORT1:
        /* OPN logs only use port 0; the SSG registers (0x00-0x0F) are part of bank 0 */
        reg = get_vgm_data();
        val = get_vgm_data();
        OPNA_WRITE((cmd == CMD_OPNA_PORT1) ? 1 : 0, reg, val);
        break;
      case CMD_SCC:
        port = get_vgm_data();
        reg = get_vgm_data();
        val = get_vgm_data();
        if(!(port & 0x80))      /* bit 7 selects chip 2, not supported */
        {
          switch(port)
          {
            case 0:
              SCC_WRITE(SCC_WAVEFORM + reg, val);
              break;
            case 1:
              SCC_WRITE(SCC_FREQUENCY + reg, val);
              break;
            case 2:
              SCC_WRITE(SCC_VOLUME + reg, val);
              break;
            case 3:
              SCC_WRITE(SCC_ON_OFF + reg, val);
              break;
          }
        }
        break;
      case CMD_PSG:
        reg = get_vgm_data();
        val = get_vgm_data();
        if(!(reg & 0x80))
          PSG_1_WRITE(reg, val);
        else if(g_dual_psg)     /* bit 7 selects chip 2 */
          PSG_2_WRITE(reg & 0x7F, val);
        break;
      case CMD_SA1099:
        reg = get_vgm_data();
        val = get_vgm_data();
        if(!(reg & 0x80))       /* bit 7 selects chip 2, not supported */
          g_player_interface->write_saa1099_register(reg, val);
        break;
      case CMD_WAIT:
        wait = get_vgm_data();
        wait |= (uint16_t)get_vgm_data() << 8;
        add_wait(wait);
        break;
      case CMD_WAIT_735:
        add_wait(735);
        break;
      case CMD_WAIT_882:
        add_wait(882);
        break;
      case CMD_DATA_BLOCK:
        /* OPL4 RAM / YM2608 ADPCM blocks at the start of the data are uploaded in load().
         * Any other data block is skipped. */
        get_vgm_data();                 /* compatibility byte (0x66) */
        get_vgm_data();                 /* data type */
        skip_bytes(get_vgm_u32());
        break;
      case CMD_DATA_END:
        g_eof = true;
        break;
      default:
        if(cmd >= CMD_WAIT_N && cmd <= CMD_WAIT_N + 0xF)
          add_wait((cmd & 0x0F) + 1);
        else
          skip_operands(operand_count(cmd));    /* command for a chip we don't play */
        break;
    }
  }

  g_delay_counter -= VGM_STEP_VALUE;
  return true;
}

/* =========================================================
 * Data stream access
 * ========================================================= */

static void activate_segment(uint8_t index)
{
  g_segment_index = index;
  g_player_interface->memory_activate_segment(g_segment_list[index]);
}

static void next_segment(void)
{
  if(g_segment_index < g_last_segment)
  {
    activate_segment(g_segment_index + 1);
    g_song_data = SONG_BASE;
  }
  else
  {
    /* Ran off the end of the data (end of file or truncated command).
     * Keep the pointer inside the mapped window; the stream is flagged as ended. */
    g_eof = true;
    g_song_data = SONG_BASE;
  }
}

static uint8_t get_vgm_data(void)
{
  uint8_t data = *g_song_data++;
  if(g_song_data == SONG_END) next_segment();

  return data;
}

static uint32_t get_vgm_u32(void)
{
  uint32_t value;

  value  = get_vgm_data();
  value |= (uint32_t)get_vgm_data() << 8;
  value |= (uint32_t)get_vgm_data() << 16;
  value |= (uint32_t)get_vgm_data() << 24;

  return value;
}

static void skip_bytes(uint32_t count)
{
  while(count > 0 && !g_eof)
  {
    const uint16_t room = (uint16_t)(SONG_END - g_song_data);
    const uint16_t step = (count < room) ? (uint16_t)count : room;

    g_song_data += step;
    count -= step;

    if(g_song_data == SONG_END) next_segment();
  }
}

static void skip_operands(uint8_t count)
{
  while(count--) get_vgm_data();
}

static bool at_end(void)
{
  return g_eof || (g_segment_index == g_last_segment && g_song_data >= g_end_ptr);
}

static void seek_data(uint32_t index)
{
  activate_segment((uint8_t)(index / SONG_DATA_SIZE));
  g_song_data = SONG_BASE;
  g_song_data += (uint16_t)(index % SONG_DATA_SIZE);
  g_eof = false;
}

/* Called when the end of the data is reached. Returns true when playback continues. */
static bool restart_or_stop(void)
{
  /* A whole pass without any wait command would spin forever */
  if(g_wrap_pending) return false;

  if(g_loop_enabled)
  {
    seek_data(g_loop_index);
    g_wrap_pending = true;
    return true;
  }

#if VGM_RESTART_IF_NO_LOOP
  seek_data(0);
  g_wrap_pending = true;
  return true;
#else
  return false;
#endif
}

static void add_wait(uint16_t samples)
{
  g_delay_counter += samples;
  if(g_delay_counter < samples) g_delay_counter = 0xFFFF;   /* saturate on overflow */

  if(samples) g_wrap_pending = false;
}

/* Number of operand bytes following a command we don't handle ourselves */
static uint8_t operand_count(uint8_t cmd)
{
  static const uint8_t stream_control[6] = { 4, 4, 5, 10, 1, 4 };   /* 0x90 - 0x95 */

  if(cmd <= 0x2F) return 0;
  if(cmd <= 0x3F) return 1;
  if(cmd <= 0x4E) return 2;
  if(cmd <= 0x50) return 1;
  if(cmd <= 0x5F) return 2;
  if(cmd == 0x64) return 3;
  if(cmd == 0x68) return 11;
  if(cmd <  0x90) return 0;
  if(cmd <= 0x95) return stream_control[cmd - 0x90];
  if(cmd <  0xA0) return 0;
  if(cmd <= 0xBF) return 2;
  if(cmd <= 0xDF) return 3;

  return 4;
}

/* =========================================================
 * Chip access
 * ========================================================= */

/* Uploads one YMF278B data block to the OPL4 sample RAM, if it targets the RAM.
 * The file is positioned right after the 7 byte block header; block_size is the
 * size from that header. The initial song segment is used as staging buffer,
 * it is overwritten by the song data afterwards.
 *
 * Block type 0x87 is RAM data. Some captures store the RAM contents as a type
 * 0x84 (ROM) block instead, with a start address at or above the RAM base
 * (0x200000). Real ROM blocks start below that and are not needed: skipped. */
static void upload_opl4_ram(uint8_t block_type, uint32_t block_size)
{
  uint32_t header[2];                   /* total RAM size, start address */
  uint32_t start;
  uint32_t length;
  uint16_t offset;
  uint16_t step;

  if(block_size < 8 || g_player_interface->file_read(header, 8) != 8)
    return;

  start = header[1];
  length = block_size - 8;

  if(block_type == VGM_BLOCK_OPL4_RAM)
  {
    /* Start may be given relative to the RAM or as an absolute OPL4 address */
    if(start < VGM_OPL4_RAM_BASE) start += VGM_OPL4_RAM_BASE;
  }
  else if(start < VGM_OPL4_RAM_BASE)
  {
    return;                             /* real ROM data */
  }

  g_player_interface->memory_activate_segment(g_player_interface->memory_get_initial_segment());

  /* Memory access mode, then set the write address */
  OPL_WAVE_WRITE(0x02, 0x11);
  OPL_WAVE_WRITE(0x03, (start >> 16) & 0x3F);
  OPL_WAVE_WRITE(0x04, (start >> 8) & 0xFF);
  OPL_WAVE_WRITE(0x05, start & 0xFF);

  while(length > 0)
  {
    const uint16_t request = (length < SONG_DATA_SIZE) ? (uint16_t)length : SONG_DATA_SIZE;
    const uint16_t got = g_player_interface->file_read_to_segment(0, request);

    if(got == 0) break;

    /* Hand the data to the host in small pieces */
    for(offset = 0; offset < got; offset += step)
    {
      step = ((got - offset) < VGM_OPL4_WRITE_CHUNK) ? (got - offset) : VGM_OPL4_WRITE_CHUNK;
      g_player_interface->write_opl_wave_data(SONG_BASE + offset, step);
    }

    length -= got;
  }

  g_player_interface->wait_for_opl_wave_load();

  /* Back to sound generation mode */
  OPL_WAVE_WRITE(0x02, 0x10);
}

/* Uploads one YM2608 ADPCM-B (type 0x81) data block to the OPNA ADPCM RAM.
 * The file is positioned right after the 7 byte block header; block_size is the
 * size from that header. The initial song segment is used as staging buffer,
 * it is overwritten by the song data afterwards.
 *
 * NOTE: the register sequence follows the YM2608 memory write procedure (control 1
 * = 0x60, addresses in 32 byte units) but is not verified on hardware yet. Data
 * bytes are only paced by the BUSY wait of the driver, there is no BRDY check. */
static void upload_opna_adpcm(uint32_t block_size)
{
  uint32_t header[2];                   /* total size, start address */
  uint32_t start;
  uint32_t stop;
  uint32_t length;
  uint16_t i;

  if(block_size < 8 || g_player_interface->file_read(header, 8) != 8)
    return;

  start = header[1];
  length = block_size - 8;
  if(length == 0) return;
  stop = start + length - 1;

  g_player_interface->memory_activate_segment(g_player_interface->memory_get_initial_segment());

  OPNA_WRITE(1, OPNA_ADPCM_CONTROL1, 0x01);                  /* reset */
  OPNA_WRITE(1, OPNA_ADPCM_CONTROL1, 0x60);                  /* external memory, write */
  OPNA_WRITE(1, OPNA_ADPCM_CONTROL2, 0x02);                  /* 8 bit DRAM */
  OPNA_WRITE(1, OPNA_ADPCM_START_L, (uint8_t)(start >> 5));
  OPNA_WRITE(1, OPNA_ADPCM_START_H, (uint8_t)(start >> 13));
  OPNA_WRITE(1, OPNA_ADPCM_STOP_L,  (uint8_t)(stop >> 5));
  OPNA_WRITE(1, OPNA_ADPCM_STOP_H,  (uint8_t)(stop >> 13));
  OPNA_WRITE(1, OPNA_ADPCM_LIMIT_L, 0xFF);
  OPNA_WRITE(1, OPNA_ADPCM_LIMIT_H, 0xFF);

  while(length > 0)
  {
    const uint16_t request = (length < SONG_DATA_SIZE) ? (uint16_t)length : SONG_DATA_SIZE;
    const uint16_t got = g_player_interface->file_read_to_segment(0, request);

    if(got == 0) break;

    for(i = 0; i < got; i++)
      OPNA_WRITE(1, OPNA_ADPCM_DATA, SONG_BASE[i]);

    length -= got;
  }

  OPNA_WRITE(1, OPNA_ADPCM_CONTROL1, 0x01);                  /* back to idle */
  OPNA_WRITE(1, OPNA_ADPCM_CONTROL1, 0x00);
}

/* Scans the setup commands at the start of the VGM data (everything before the
 * first wait) and uploads every OPL4 RAM block (see upload_opl4_ram) or YM2608
 * ADPCM block (see upload_opna_adpcm) found. Returns the file position
 * where the song data to keep in memory starts: past the data blocks that sit at
 * the very start. Blocks further in are not kept either way: update() skips them. */
static uint32_t upload_data_blocks(uint32_t pos, uint32_t end)
{
  uint8_t  header[6];                   /* 0x66, type, size (u32) */
  uint8_t  cmd;
  uint32_t size;
  uint32_t scan = pos;
  uint32_t keep = pos;
  bool     leading = true;

  while(scan < end)
  {
    g_player_interface->file_seek((int32_t)scan, FILE_SEEK_START);
    if(g_player_interface->file_read(&cmd, 1) != 1) break;

    if(cmd == CMD_DATA_BLOCK)
    {
      if(g_player_interface->file_read(header, sizeof(header)) != sizeof(header)) break;

      size  = header[2];
      size |= (uint32_t)header[3] << 8;
      size |= (uint32_t)header[4] << 16;
      size |= (uint32_t)header[5] << 24;

      if(end - scan < 7 || size > end - scan - 7) break;   /* corrupt block */

      if(g_device_type == VGM_DEVICE_ID_YMF278B &&
         (header[1] == VGM_BLOCK_OPL4_RAM || header[1] == VGM_BLOCK_OPL4_ROM))
        upload_opl4_ram(header[1], size);
      else if(g_device_type == VGM_DEVICE_ID_YM2608 && header[1] == VGM_BLOCK_YM2608_DELTAT)
        upload_opna_adpcm(size);

      scan += 7 + size;
      if(leading) keep = scan;
      continue;
    }

    /* The first wait or the end command finishes the setup phase */
    if(cmd == CMD_WAIT || cmd == CMD_WAIT_735 || cmd == CMD_WAIT_882 ||
       cmd == CMD_DATA_END || (cmd >= CMD_WAIT_N && cmd <= CMD_WAIT_N + 0xF))
      break;

    leading = false;
    scan += 1 + operand_count(cmd);
  }

  return keep;
}

/* bank 0 = first OPL register array (chip / port), bank 1 = second */
static void opl_write(uint8_t bank, uint8_t reg, uint8_t val)
{
  if(bank == 0)
  {
    OPL_1_WRITE(reg, val);
  }
  else
  {
    OPL_2_WRITE(reg, val);
  }
}

/* =========================================================
 * GD3 tag
 * ========================================================= */

static void read_gd3(uint32_t gd3_abs)
{
  uint8_t  header[12];
  uint16_t ch;
  uint16_t budget = GD3_SCAN_LIMIT;
  uint8_t  index = 0;
  uint8_t  pos = 0;
  char*    dest;

  g_player_interface->file_seek((int32_t)gd3_abs, FILE_SEEK_START);
  if(g_player_interface->file_read(header, sizeof(header)) != sizeof(header)) return;
  if(memcmp(header, GD3_HEADER_ID, 4) != 0) return;

  while(index <= GD3_AUTHOR_INDEX && budget--)
  {
    if(g_player_interface->file_read(&ch, 2) != 2) break;

    if(ch == 0)
    {
      index++;
      pos = 0;
      continue;
    }

    dest = 0;
    if(index == 0) dest = g_title;
    else if(index == GD3_AUTHOR_INDEX) dest = g_author;

    /* Fold UTF-16 to printable ASCII; buffers are zeroed so they stay terminated */
    if(dest && pos < GD3_STRING_MAX)
      dest[pos++] = (ch >= 0x20 && ch < 0x7F) ? (char)ch : '?';
  }
}

/* =========================================================
 * Device detection
 * ========================================================= */

/* Tells the host which audio hardware this file needs */
static void use_audio_types(void)
{
  switch(g_device_type)
  {
    case VGM_DEVICE_ID_YM3526:
    case VGM_DEVICE_ID_Y8950:       /* FM part only, ADPCM data blocks are skipped */
      g_player_interface->use_audio_type(AUDIO_TYPE_OPL1);
      break;
    case VGM_DEVICE_ID_YM3812:
      g_player_interface->use_audio_type(AUDIO_TYPE_OPL2);
      break;
    case VGM_DEVICE_ID_YM3812_DUAL:
      g_player_interface->use_audio_type(AUDIO_TYPE_OPL2_DUAL);
      break;
    case VGM_DEVICE_ID_YMF262:
      g_player_interface->use_audio_type(AUDIO_TYPE_OPL3);
      break;
    case VGM_DEVICE_ID_YMF278B:
      g_player_interface->use_audio_type(AUDIO_TYPE_OPL4_FM);
      g_player_interface->use_audio_type(AUDIO_TYPE_OPL4_WAVE);
      break;
    case VGM_DEVICE_ID_YM2151:
      g_player_interface->use_audio_type(AUDIO_TYPE_OPM);
      break;
    case VGM_DEVICE_ID_K051649:
      g_player_interface->use_audio_type(AUDIO_TYPE_SCC);
      break;
    case VGM_DEVICE_ID_AY8910:
    case VGM_DEVICE_ID_AY8930:
      g_player_interface->use_audio_type(g_dual_psg ? AUDIO_TYPE_PSG_DUAL : AUDIO_TYPE_PSG);
      break;
    case VGM_DEVICE_ID_SAA1099:
      g_player_interface->use_audio_type(AUDIO_TYPE_SAA1099);
      break;
    case VGM_DEVICE_ID_YM2203:      /* an OPN log is a subset of the OPNA registers */
    case VGM_DEVICE_ID_YM2608:
      g_player_interface->use_audio_type(AUDIO_TYPE_OPNA);
      break;
    default:
      break;
  }

  /* OPLL (MSX-MUSIC), either on its own or next to the chip selected above */
  if(g_has_opll)
    g_player_interface->use_audio_type(AUDIO_TYPE_OPLL);
}

static bool detect_device(void)
{
  const VGM_HEADER* h = &g_vgm_header;

  g_dual_psg = false;

  /* A second OPLL (clock bit 30, written with command 0xA1) is not played */
  g_has_opll = (h->ym2413Clock & VGM_CLOCK_MASK) != 0;

  if(h->ym3526Clock & VGM_CLOCK_MASK)  { g_device_type = VGM_DEVICE_ID_YM3526;  return true; }
  if(h->y8950Clock & VGM_CLOCK_MASK)   { g_device_type = VGM_DEVICE_ID_Y8950;   return true; }

  if(h->ym3812Clock & VGM_CLOCK_MASK)
  {
    g_device_type = (h->ym3812Clock & VGM_DUAL_BIT) ? VGM_DEVICE_ID_YM3812_DUAL : VGM_DEVICE_ID_YM3812;
    return true;
  }

  if(h->ymf262Clock & VGM_CLOCK_MASK)  { g_device_type = VGM_DEVICE_ID_YMF262;  return true; }
  if(h->ymf278bClock & VGM_CLOCK_MASK) { g_device_type = VGM_DEVICE_ID_YMF278B; return true; }
  if(h->ym2151Clock & VGM_CLOCK_MASK)  { g_device_type = VGM_DEVICE_ID_YM2151;  return true; }
  if(h->ym2608Clock & VGM_CLOCK_MASK)  { g_device_type = VGM_DEVICE_ID_YM2608;  return true; }
  if(h->ym2203Clock & VGM_CLOCK_MASK)  { g_device_type = VGM_DEVICE_ID_YM2203;  return true; }
  if(h->k051649Clock & VGM_CLOCK_MASK) { g_device_type = VGM_DEVICE_ID_K051649; return true; }

  if(h->ay8910Clock & VGM_CLOCK_MASK)
  {
    g_dual_psg = (h->ay8910Clock & VGM_DUAL_BIT) != 0;
    g_device_type = (h->ayType == 0x03) ? VGM_DEVICE_ID_AY8930 : VGM_DEVICE_ID_AY8910;
    return true;
  }

  if(h->saa1099Clock & VGM_CLOCK_MASK) { g_device_type = VGM_DEVICE_ID_SAA1099; return true; }

  /* Nothing else in the file: OPLL is the main device */
  if(g_has_opll) { g_device_type = VGM_DEVICE_ID_YM2413; return true; }

  return false;
}