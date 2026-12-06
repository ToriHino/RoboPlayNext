/*
 * Definition of supported audio types and backends for the players
 */

#ifndef __PLAYER_HOST_AUDIO_TYPES_H
#define __PLAYER_HOST_AUDIO_TYPES_H

#include <stdbool.h>
#include <stdint.h>

/* =========================================================
 * Constants
 * ========================================================= */

typedef enum
{
  OPL_BACKEND_NONE,
  OPL_BACKEND_MSX_AUDIO,
  OPL_BACKEND_MOONSOUND
} OPL_BACKEND;

typedef enum
{
  OPLL_BACKEND_NONE,
  OPLL_BACKEND_MSX_MUSIC
} OPLL_BACKEND;

typedef enum
{
  ADPCM_BACKEND_NONE,
  ADPCM_BACKEND_MSX_AUDIO,
  ADPCM_BACKEND_MOONSOUND
} ADPCM_BACKEND;

typedef enum
{
  MIDI_BACKEND_NONE,
  MIDI_BACKEND_MSX_MIDI,
  MIDI_BACKEND_MIDI_PAC,
  MIDI_BACKEND_MUSIC_MODULE
} MIDI_BACKEND;

typedef enum
{
  OPM_BACKEND_NONE,
  OPM_BACKEND_SFG
} OPM_BACKEND;

typedef enum
{
  OPNA_BACKEND_NONE,
  OPNA_BACKEND_MAKOTO
} OPNA_BACKEND;
  
typedef enum
{
  PSG_BACKEND_NONE,
  PSG_BACKEND_SINGLE,
  PSG_BACKEND_DUAL,
  PSG_BACKEND_DARKY,
  PSG_BACKEND_MAKOTO
} PSG_BACKEND;

typedef enum
{
  SAA1099_BACKEND_NONE,
  SAA1099_BACKEND_SOUNDSTAR
} SAA1099_BACKEND;

typedef enum
{
  SCC_BACKEND_NONE,
  SCC_BACKEND_KONAMI
} SCC_BACKEND;

typedef enum
{
  SID_BACKEND_NONE,
  SID_BACKEND_PLAYSONIQ,
  SID_BACKEND_MOONSOUND
} SID_BACKEND;

#define PLAYER_HOST_AUDIO_EXPECT_MSX_AUDIO  0x0001U
#define PLAYER_HOST_AUDIO_EXPECT_MOONSOUND  0x0002U
#define PLAYER_HOST_AUDIO_EXPECT_MSX_MIDI   0x0004U
#define PLAYER_HOST_AUDIO_EXPECT_MSX_MUSIC  0x0008U
#define PLAYER_HOST_AUDIO_EXPECT_SFG        0x0010U
#define PLAYER_HOST_AUDIO_EXPECT_SOUNDSTAR  0x0020U
#define PLAYER_HOST_AUDIO_EXPECT_SCC        0x0040U
#define PLAYER_HOST_AUDIO_EXPECT_PLAYSONIQ  0x0080U

/* =========================================================
 * Data structures
 * ========================================================= */

typedef struct PLAYER_HOST_AUDIO_DEVICE_FLAGS
{
  bool darky_available;
  bool makoto_available;
  bool msx_audio_available;
  bool moonsound_available;
  bool msx_midi_available;
  bool midi_pac_available;
  bool music_module_available;
  bool msx_music_available;
  bool sfg_available;
  bool psg_available;
  bool psg_2_available;
  bool soundstar_available;
  bool scc_available;
  bool playsoniq_available;
} PLAYER_HOST_AUDIO_DEVICE_FLAGS;

typedef struct PLAYER_HOST_AUDIO_SELECTION
{
  OPL_BACKEND opl_backend;
  OPLL_BACKEND opll_backend;
  ADPCM_BACKEND adpcm_backend;
  MIDI_BACKEND midi_backend;
  OPM_BACKEND opm_backend;
  OPNA_BACKEND opna_backend;
  PSG_BACKEND psg_backend;
  SAA1099_BACKEND saa1099_backend;
  SCC_BACKEND scc_backend;
  SID_BACKEND sid_backend;
  uint8_t opl_mode;
  bool set_opl_mode;
  uint16_t expected_devices;
  uint32_t declared_types;    /* bit n is set when the player declares AUDIO_TYPE n */
  bool opl2_stereo_converted; /* Player declared OPL2 and the host converted it to dual OPL2 */
} PLAYER_HOST_AUDIO_SELECTION;

/* =========================================================
 * Player Globals
 * ========================================================= */

/* The one selection: what the player has declared, and what is bound */
extern PLAYER_HOST_AUDIO_SELECTION g_audio_selection;

#endif /* __PLAYER_HOST_AUDIO_TYPES_H */