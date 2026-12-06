/*
 * VGM: Video Game Music player implementation for RoboPlay
 */

#ifndef VGM_H
#define VGM_H

#include <stdint.h>

/* =========================================================
 * Constants
 * ========================================================= */

 #define VGM_MAX_SEGMENTS        256

/* TODO: set to the value memory_allocate_segment() returns when out of memory */
#define VGM_NO_SEGMENT          0xFF

/* 0: stop (update() returns false) at the end of a song without loop point.
 * 1: restart from the beginning instead (old behaviour). */
#define VGM_RESTART_IF_NO_LOOP  0

#define GD3_STRING_MAX          48      /* characters kept per GD3 string */
#define GD3_SCAN_LIMIT          512     /* max UTF-16 characters scanned */
#define GD3_AUTHOR_INDEX        6       /* strings: 0 title, 1 title(JP), 2 game, 3 game(JP),
                                           4 system, 5 system(JP), 6 author */

/* OPL timer registers (not forwarded to the hardware) */
#define IS_OPL_TIMER_REG(r)     ((r) >= 2 && (r) <= 4)

/* OPLL registers that are forwarded: 0x00-0x38, except the test register 0x0F */
#define IS_OPLL_REG(r)          ((r) != 0x0F && (r) <= 0x38)


#define SONG_END                ((uint8_t*)(SONG_BASE_ADDRESS + SONG_DATA_SIZE))


#define VGM_HEADER_MIN  0x80        /* size of a v1.51 header; the minimum we accept */
#define VGM_MIN_VERSION 0x100       /* BCD: v1.00; older headers are handled by clearing the fields past the data offset */
#define VGM_HEADER_ID   "Vgm "      /* header ident (a .vgz fails this check on purpose) */
#define GD3_HEADER_ID   "Gd3 "      /* GD3 tag header ident */

/* Header fields that hold offsets are relative to their own position in the
 * header: absolute position = field position + field value. */
#define OFFSET_EOF      0x04        /* End Of File offset */
#define OFFSET_GD3      0x14        /* GD3 tag offset */
#define OFFSET_LOOP     0x1C        /* Loop offset */
#define OFFSET_DATA     0x34        /* VGM data offset */
#define OFFSET_LOOPBASE 0x7E        /* Loop base offset */
#define OFFSET_LOOPMOD  0x7F        /* Loop modifier offset */
#define VGM_DATA_DEFAULT 0x40       /* data start when the data offset field is 0 */

#define VGM_DUAL_BIT    0x40000000UL /* VGM flag for dual-chip feature */
#define VGM_CLOCK_MASK  0x3FFFFFFFUL /* clock value without the flag bits */

#define CMD_OPL2        0x5A        /* YM3812, write value <dd> to register <aa> */
#define CMD_OPL1        0x5B        /* YM3526, write value <dd> to register <aa> */
#define CMD_OPL         0x5C        /* Y8950, write value <dd> to register <aa> */
#define CMD_OPL3_PORT0  0x5E        /* YMF262 port 0, write value <dd> to register <aa> */
#define CMD_OPL3_PORT1  0x5F        /* YMF262 port 1, write value <dd> to register <aa> */
#define CMD_WAIT        0x61        /* Wait <n> samples, <n> can range from 0 to 65535 (approx 1.49 seconds) */
#define CMD_WAIT_735    0x62        /* wait 735 samples (60th of a second) */
#define CMD_WAIT_882    0x63        /* wait 882 samples (50th of a second) */
#define CMD_DATA_END    0x66        /* end of sound data */
#define CMD_DATA_BLOCK  0x67        /* data block: 0x66 tt ss ss ss ss, followed by <ss> bytes */
#define CMD_WAIT_N      0x70        /* wait <n+1> samples, <n> can range from 0 to 15 */
#define CMD_PSG         0xA0        /* AY8910: write value dd to register aa (bit 7 of aa = chip 2) */
#define CMD_OPL2_2ND    0xAA        /* YM3812 chip 2, write value <dd> to register <aa> */
#define CMD_OPL4        0xD0        /* YMF278B port pp, write value dd to register aa */

#define CMD_OPLL        0x51        /* YM2413, write value dd to register aa */
#define CMD_OPM         0x54        /* YM2151, write value dd to register aa */
#define CMD_OPN         0x55        /* YM2203, write value dd to register aa (SSG included) */
#define CMD_OPNA_PORT0  0x56        /* YM2608 port 0, write value dd to register aa (bank 0) */
#define CMD_OPNA_PORT1  0x57        /* YM2608 port 1, write value dd to register aa (bank 1) */

#define CMD_SCC         0xD2        /* SCC port pp, write value dd to register aa */

#define CMD_SA1099      0xBD        /* SAA1099 write value dd to register aa (bit 7 of aa = chip 2) */

/* YMF278B (OPL4) data blocks. Each holds the total size (u32), the start address
 * (u32) and then the data. Type 0x87 is RAM data. Type 0x84 is ROM data, which is not
 * needed (the MoonSound has the same ROM), except when its start address is in the
 * RAM area: some captures store the RAM contents that way. */
#define VGM_BLOCK_OPL4_ROM  0x84
#define VGM_BLOCK_OPL4_RAM  0x87
#define VGM_OPL4_RAM_BASE   0x200000UL  /* OPL4 sample RAM starts here (headers at 0x200000) */
#define VGM_OPL4_WRITE_CHUNK 256        /* bytes per write_opl_wave_data call */

#define VGM_FREQUENCY   44100.0     /* VGM base sample frequency */
#define VGM_REPLAY_FREQ 735         /* VGM replay frequency (ticks per second) */
#define VGM_STEP_VALUE  60          /* samples per tick: VGM_FREQUENCY / VGM_REPLAY_FREQ */

/* YM2608 data block 0x81: ADPCM-B (DELTA-T) sample data. Holds the total size (u32),
 * the start address (u32) and then the data. Uploaded to the OPNA ADPCM RAM in load(). */
#define VGM_BLOCK_YM2608_DELTAT 0x81

/* YM2608 ADPCM-B registers (bank 1) used for the RAM upload */
#define OPNA_ADPCM_CONTROL1     0x00
#define OPNA_ADPCM_CONTROL2     0x01
#define OPNA_ADPCM_START_L      0x02
#define OPNA_ADPCM_START_H      0x03
#define OPNA_ADPCM_STOP_L       0x04
#define OPNA_ADPCM_STOP_H       0x05
#define OPNA_ADPCM_DATA         0x08
#define OPNA_ADPCM_LIMIT_L      0x0C
#define OPNA_ADPCM_LIMIT_H      0x0D

#ifndef OPNA_WRITE
#define OPNA_WRITE(bank, reg, val) g_player_interface->write_opna_register((bank), (reg), (val))
#endif

#define SCC_WAVEFORM    0x00
#define SCC_FREQUENCY   0x80
#define SCC_VOLUME      0x8A
#define SCC_ON_OFF      0x8F

/* =========================================================
 * Data structures
 * ========================================================= */

typedef enum
{
    VGM_DEVICE_ID_YM3526,
    VGM_DEVICE_ID_Y8950,
    VGM_DEVICE_ID_YM3812,
    VGM_DEVICE_ID_YM3812_DUAL,
    VGM_DEVICE_ID_YMF262,
    VGM_DEVICE_ID_YMF278B,
    VGM_DEVICE_ID_YM2151,
    VGM_DEVICE_ID_K051649,
    VGM_DEVICE_ID_AY8910,
    VGM_DEVICE_ID_AY8930,
    VGM_DEVICE_ID_SAA1099,
    VGM_DEVICE_ID_YM2413,
    VGM_DEVICE_ID_YM2203,
    VGM_DEVICE_ID_YM2608,

    VGM_DEVICE_ID_CARD
} VGM_DEVICE_ID;

/* Mirrors the on-disk header (0xE5 bytes). SDCC does not pad structs on Z80,
 * so no packing attribute is needed; the typedef below fails to compile if
 * the layout ever stops matching. */
typedef struct 
{
    uint32_t vgmIdent;
    uint32_t eofOffset;
    uint32_t version;
    uint32_t sn76589Clock;

    uint32_t ym2413Clock;
    uint32_t gd3Offset;
    uint32_t totalNrSamples;
    uint32_t loopOffset;

    uint32_t loopNrSamples;
    uint32_t rate;
    uint16_t snFeedback;
    uint8_t  snw;
    uint8_t  sf;
    uint32_t ym2612Clock;

    uint32_t ym2151Clock;
    uint32_t vgmDataOffset;
    uint32_t segaPCMClock;
    uint32_t spcmInterface;

    uint32_t rf5c68Clock;
    uint32_t ym2203Clock;
    uint32_t ym2608Clock;
    uint32_t ym2610bClock;

    uint32_t ym3812Clock;
    uint32_t ym3526Clock;
    uint32_t y8950Clock;
    uint32_t ymf262Clock;

    uint32_t ymf278bClock;
    uint32_t ymf271Clock;
    uint32_t ymz280bClock;
    uint32_t rf5c164Clock;

    uint32_t pwmClock;
    uint32_t ay8910Clock;
    uint8_t  ayType;
    uint8_t  ayFlags;
    uint8_t  ym2203AyFlags;
    uint8_t  ym2608AyFlags;

    uint8_t  volumeModifier;
    uint8_t  reserved;
    uint8_t  loopBase;

    uint8_t  loopModifier;

    uint32_t gbDMGClock;
    uint32_t nesAPUClock;
    uint32_t multiPCMClock;
    uint32_t uPD7759Clock;
    uint32_t okiM6258Clock;
    uint8_t  okiM6258Flags;
    uint8_t  k054539Flags;
    uint8_t  c140Type;
    uint8_t  reserved_2;
    uint32_t okiM6295Clock;
    uint32_t k051649Clock;
    uint32_t k054539Clock;
    uint32_t huC6280Clock;
    uint32_t c140Clock;
    uint32_t k053260Clock;
    uint32_t pokeyClock;
    uint32_t qSoundClock;

    uint32_t SCSP;

    uint32_t extraOffset;

    uint32_t wSwanClock;
    uint32_t vsuClock;
    uint32_t saa1099Clock;
    uint32_t es5503Clock;
    uint32_t es5506Clock;
    uint8_t  es5503Channels;
    uint8_t  es5506Channels;
    uint8_t  c352ClockDivider;
    uint8_t  esReserved;
    uint32_t x1_010Clock;
    uint32_t C352Clock;
    uint32_t GA20Clock;
    uint8_t  reserved_3;
} VGM_HEADER;

typedef char vgm_header_size_check[(sizeof(VGM_HEADER) == 0xE5) ? 1 : -1];

/* =========================================================
 * Player Globals
 * ========================================================= */

static VGM_HEADER    g_vgm_header;
static VGM_DEVICE_ID g_device_type;

static uint8_t   g_segment_list[VGM_MAX_SEGMENTS];
static uint8_t   g_segment_index;       /* segment currently being read */
static uint8_t   g_last_segment;        /* index of the last segment holding data */

static uint8_t*  g_song_data;           /* read pointer */
static uint8_t*  g_end_ptr;             /* first byte past the data in the last segment */

static uint32_t  g_vgm_size;            /* bytes of command data actually loaded */
static uint32_t  g_loop_index;          /* loop point as index into the data */
static uint16_t  g_delay_counter;       /* samples until the next command, relative to tick start */

static bool      g_eof;                 /* read pointer ran past the end / end command seen */
static bool      g_loop_enabled;
static bool      g_wrap_pending;        /* looped/restarted since the last wait command */
static bool      g_dual_psg;            /* two AY8910/AY8930 chips */
static bool      g_has_opll;            /* file has YM2413 data (alone or next to another chip) */

static char      g_title[GD3_STRING_MAX + 1];
static char      g_author[GD3_STRING_MAX + 1];

/* =========================================================
 * Function declarations
 * ========================================================= */

static bool detect_device(void);
static void read_gd3(uint32_t gd3_abs);
static void opl_write(uint8_t bank, uint8_t reg, uint8_t val);
static void seek_data(uint32_t index);
static uint8_t get_vgm_data(void);
static uint32_t get_vgm_u32(void);
static void skip_bytes(uint32_t count);
static void skip_operands(uint8_t count);
static bool at_end(void);
static bool restart_or_stop(void);
static void add_wait(uint16_t samples);
static uint8_t operand_count(uint8_t cmd);
static void upload_opl4_ram(uint8_t block_type, uint32_t block_size);
static uint32_t upload_data_blocks(uint32_t pos, uint32_t end);
static void upload_opna_adpcm(uint32_t block_size);
static void use_audio_types(void);


#endif /* VGM_H */