#include "player_interface.h"

#include "darky/Darky.h"
#include "midi_pac/MIDI-PAC.h"
#include "moonsound/MoonSound.h"
#include "msx_audio/MSX-AUDIO.h"
#include "msx_midi/MSX-MIDI.h"
#include "msx_music/MSX-MUSIC.h"
#include "music_module/MusicModule.h"
#include "playsoniq/PlaySoniq.h"
#include "psg/MSX-PSG.h"
#include "scc/Konami-SCC.h"
#include "sfg/SFG-0x.h"
#include "soundstar/SoundStar.h"

#include "opl.h"

#include "config.h"
#include "page_mapping.h"

#include "dialog.h"
#include "msx_devices_availability.h"

#include "player_host_audio_backend.h"
#include "player_host_audio.h"

/* Values returned by stubs when no device is selected */
#define NO_DEVICE_READ_VALUE      0xFF  /* open bus */
#define NO_DEVICE_STATUS_VALUE    0x00

/* Upper bound on polls while waiting for an OPL4 wave load, so a missing or
 * unresponsive MoonSound cannot hang the player. */
#define OPL_WAVE_LOAD_MAX_POLLS   0xFFFF

/* The one and only selection: filled in as the player declares its devices,
 * and always the one the drivers are bound to. */
PLAYER_HOST_AUDIO_SELECTION g_audio_selection;

static PLAYER_HOST_AUDIO_DEVICE_FLAGS g_device_flags;

/* Set when the current OPL2 player is being converted to dual OPL2 */
static bool g_opl_stereo_active = false;

/* -------------------------------------------------------------------------
 * No-op stubs (one per distinct signature)
 * ---------------------------------------------------------------------- */

static void stub_write_register(const uint8_t reg, const uint8_t value)
{
  (void)reg;
  (void)value;
}

static uint8_t stub_read_register(const uint8_t reg)
{
  (void)reg;
  return NO_DEVICE_READ_VALUE;
}

static uint8_t stub_read_status(void)
{
  return NO_DEVICE_STATUS_VALUE;
}

static void stub_write_data(const uint8_t * const data, const uint16_t size)
{
  (void)data;
  (void)size;
}

static void stub_wait(void)
{
}

static void stub_midi_1(uint8_t data)
{
  (void)data;
}

static void stub_midi_2(uint8_t data_1, uint8_t data_2)
{
  (void)data_1;
  (void)data_2;
}

static void stub_midi_3(uint8_t data_1, uint8_t data_2, uint8_t data_3)
{
  (void)data_1;
  (void)data_2;
  (void)data_3;
}

static void stub_scc_waveform(const uint8_t channel, const uint8_t *waveform)
{
  (void)channel;
  (void)waveform;
}

static void stub_scc_frequency(const uint8_t channel, const uint16_t frequency)
{
  (void)channel;
  (void)frequency;
}

/* -------------------------------------------------------------------------
 * OPL backends
 * ---------------------------------------------------------------------- */

typedef struct
{
  void    (*write_fm)(const uint8_t reg, const uint8_t value);
  uint8_t (*read_fm)(const uint8_t reg);
  void    (*write_fm_1)(const uint8_t reg, const uint8_t value);
  uint8_t (*read_fm_1)(const uint8_t reg);
  uint8_t (*read_status)(void);
  void    (*write_wave)(const uint8_t reg, const uint8_t value);
  uint8_t (*read_wave)(const uint8_t reg);
  void    (*write_wave_data)(const uint8_t * const data, const uint16_t size);
  void    (*wait_wave_load)(void);
} HOST_OPL_OPS;

static void moonsound_wait_for_wave_load(void)
{
  uint16_t polls = OPL_WAVE_LOAD_MAX_POLLS;

  while ((moonsound_read_status_register() & OPL_STATUS_LD_BIT) && --polls)
  {
  }
}

static const HOST_OPL_OPS g_opl_ops_none =
{
  stub_write_register,
  stub_read_register,
  stub_write_register,
  stub_read_register,
  stub_read_status,
  stub_write_register,
  stub_read_register,
  stub_write_data,
  stub_wait
};

/* MSX-AUDIO has a single register array and no wave memory */
static const HOST_OPL_OPS g_opl_ops_msx_audio =
{
  msx_audio_write_fm_register,
  msx_audio_read_fm_register,
  stub_write_register,
  stub_read_register,
  msx_audio_read_status,
  stub_write_register,
  stub_read_register,
  stub_write_data,
  stub_wait
};

static const HOST_OPL_OPS g_opl_ops_moonsound =
{
  moonsound_write_fm_register_array_0,
  moonsound_read_fm_register_array_0,
  moonsound_write_fm_register_array_1,
  moonsound_read_fm_register_array_1,
  moonsound_read_status_register,
  moonsound_write_wave_register,
  moonsound_read_wave_register,
  moonsound_write_wave_data,
  moonsound_wait_for_wave_load
};

/* -------------------------------------------------------------------------
 * OPL2 -> dual OPL2 (OPL4 in OPL3 mode, array 0 = left, array 1 = right)
 * ---------------------------------------------------------------------- */

#define OPL_REG_CHANNEL_FIRST  0xC0   /* feedback/connection + pan, per channel */
#define OPL_REG_CHANNEL_LAST   0xC8
#define OPL_REG_RHYTHM         0xBD
#define OPL_PAN_LEFT           0x10
#define OPL_PAN_RIGHT          0x20
#define OPL_PAN_MASK           0x30

static void moonsound_write_fm_stereo(const uint8_t reg, const uint8_t value)
{
  if (reg >= OPL_REG_CHANNEL_FIRST && reg <= OPL_REG_CHANNEL_LAST)
  {
    /* In OPL3 mode the channel is silent unless a pan bit is set, so the
     * pan bits are forced here instead of trusting the OPL2 player's value */
    const uint8_t base = (uint8_t)(value & ~OPL_PAN_MASK);

    moonsound_write_fm_register_array_0(reg, (uint8_t)(base | OPL_PAN_LEFT));
    moonsound_write_fm_register_array_1(reg, (uint8_t)(base | OPL_PAN_RIGHT));
    return;
  }

  moonsound_write_fm_register_array_0(reg, value);

  /* Registers below 0x20 (timers, test, CSM) are chip-global. On array 1 they
   * would hit OPL3 registers such as the 4-op connection select, so they
   * are not mirrored. The rhythm register only exists once in OPL3. */
  if (reg >= OPL_REG_AM_VIB && reg != OPL_REG_RHYTHM)
  {
    moonsound_write_fm_register_array_1(reg, value);
  }
}

static const HOST_OPL_OPS g_opl_ops_moonsound_stereo =
{
  moonsound_write_fm_stereo,
  moonsound_read_fm_register_array_0,
  stub_write_register,                 /* an OPL2 player never uses chip 2 directly */
  stub_read_register,
  moonsound_read_status_register,
  moonsound_write_wave_register,
  moonsound_read_wave_register,
  moonsound_write_wave_data,
  moonsound_wait_for_wave_load
};

static void player_host_bind_opl(const OPL_BACKEND backend)
{
  const HOST_OPL_OPS *ops;

  switch (backend)
  {
    case OPL_BACKEND_MSX_AUDIO:
      ops = &g_opl_ops_msx_audio;
      break;
    case OPL_BACKEND_MOONSOUND:
      ops = g_opl_stereo_active ? &g_opl_ops_moonsound_stereo : &g_opl_ops_moonsound;    
      break;
    default:
      ops = &g_opl_ops_none;
      break;
  }

  g_player_interface->write_opl_fm_register = ops->write_fm;
  g_player_interface->read_opl_fm_register = ops->read_fm;
  g_player_interface->write_opl_fm_register_1 = ops->write_fm_1;
  g_player_interface->read_opl_fm_register_1 = ops->read_fm_1;
  g_player_interface->read_opl_status = ops->read_status;
  g_player_interface->write_opl_wave_register = ops->write_wave;
  g_player_interface->read_opl_wave_register = ops->read_wave;
  g_player_interface->write_opl_wave_data = ops->write_wave_data;
  g_player_interface->wait_for_opl_wave_load = ops->wait_wave_load;
}

/* -------------------------------------------------------------------------
 * MIDI backends
 * ---------------------------------------------------------------------- */

typedef struct
{
  void (*send_1)(const uint8_t data);
  void (*send_2)(const uint8_t data_1, const uint8_t data_2);
  void (*send_3)(const uint8_t data_1, const uint8_t data_2, const uint8_t data_3);
} HOST_MIDI_OPS;

static const HOST_MIDI_OPS g_midi_ops_none =
{
  stub_midi_1,
  stub_midi_2,
  stub_midi_3
};

static const HOST_MIDI_OPS g_midi_ops_msx_midi =
{
  msx_midi_send_data_1,
  msx_midi_send_data_2,
  msx_midi_send_data_3
};

static const HOST_MIDI_OPS g_midi_ops_midi_pac =
{
  midi_pac_send_data_1,
  midi_pac_send_data_2,
  midi_pac_send_data_3
};

static const HOST_MIDI_OPS g_midi_ops_music_module =
{
  music_module_send_midi_data_1,
  music_module_send_midi_data_2,
  music_module_send_midi_data_3
};

static void player_host_bind_midi(const MIDI_BACKEND backend)
{
  const HOST_MIDI_OPS *ops;

  switch (backend)
  {
    case MIDI_BACKEND_MSX_MIDI:
      ops = &g_midi_ops_msx_midi;
      break;
    case MIDI_BACKEND_MIDI_PAC:
      ops = &g_midi_ops_midi_pac;
      break;
    case MIDI_BACKEND_MUSIC_MODULE:
      ops = &g_midi_ops_music_module;
      break;
    default:
      ops = &g_midi_ops_none;
      break;
  }

  g_player_interface->send_midi_data_1 = ops->send_1;
  g_player_interface->send_midi_data_2 = ops->send_2;
  g_player_interface->send_midi_data_3 = ops->send_3;
}

/* -------------------------------------------------------------------------
 * Single-backend device classes
 * ---------------------------------------------------------------------- */

static void player_host_bind_opll(const OPLL_BACKEND backend)
{
  if (backend == OPLL_BACKEND_MSX_MUSIC)
  {
    g_player_interface->write_opll_fm_register = msx_music_write_register;
  }
  else
  {
    g_player_interface->write_opll_fm_register = stub_write_register;
  }
}

static void player_host_bind_adpcm(const ADPCM_BACKEND backend)
{
  if (backend == ADPCM_BACKEND_MSX_AUDIO)
  {
    g_player_interface->write_adpcm_register = msx_audio_write_adpcm;
    g_player_interface->write_adpcm_data = msx_audio_write_adpcm_data;
  }
  else
  {
    g_player_interface->write_adpcm_register = stub_write_register;
    g_player_interface->write_adpcm_data = stub_write_data;
  }
}

static void player_host_bind_opm(const OPM_BACKEND backend)
{
  if (backend == OPM_BACKEND_SFG)
  {
    g_player_interface->write_opm_register = sfg_write_register;
    g_player_interface->read_opm_status = sfg_read_status_register;
  }
  else
  {
    g_player_interface->write_opm_register = stub_write_register;
    g_player_interface->read_opm_status = stub_read_status;
  }
}

static void player_host_bind_saa1099(const SAA1099_BACKEND backend)
{
  if (backend == SAA1099_BACKEND_SOUNDSTAR)
  {
    g_player_interface->write_saa1099_register = soundstar_write_register;
    g_player_interface->read_saa1099_register = soundstar_read_register;
  }
  else
  {
    g_player_interface->write_saa1099_register = stub_write_register;
    g_player_interface->read_saa1099_register = stub_read_register;
  }
}

static void player_host_bind_scc(const SCC_BACKEND backend)
{
  if (backend == SCC_BACKEND_KONAMI)
  {
    g_player_interface->write_scc_register = scc_write_register;
    g_player_interface->set_scc_waveform = scc_set_waveform;
    g_player_interface->set_scc_frequency = scc_set_frequency;
    g_player_interface->set_scc_volume = scc_set_volume;
  }
  else
  {
    g_player_interface->write_scc_register = stub_write_register;
    g_player_interface->set_scc_waveform = stub_scc_waveform;
    g_player_interface->set_scc_frequency = stub_scc_frequency;
    g_player_interface->set_scc_volume = stub_write_register;
  }
}

static void player_host_bind_sid(const SID_BACKEND backend)
{
  if (backend == SID_BACKEND_PLAYSONIQ)
  {
    g_player_interface->write_sid_register = playsoniq_sid_write_register;
    g_player_interface->read_sid_register = playsoniq_sid_read_register;
  }
  else
  {
    g_player_interface->write_sid_register = stub_write_register;
    g_player_interface->read_sid_register = stub_read_register;
  }
}

static void player_host_bind_psg(const PSG_BACKEND backend)
{
  if(backend == PSG_BACKEND_SINGLE)
  {
    g_player_interface->write_psg_register = psg_write_register;
    g_player_interface->read_psg_register = psg_read_register;
    g_player_interface->write_psg_register_1 = stub_write_register;
    g_player_interface->read_psg_register_1 = stub_read_register;
  }
  else if(backend == PSG_BACKEND_DUAL)
  {
    g_player_interface->write_psg_register = psg_write_register;
    g_player_interface->read_psg_register = psg_read_register;
    g_player_interface->write_psg_register_1 = psg2_write_register;
    g_player_interface->read_psg_register_1 = psg2_read_register;
  }
  else if(backend == PSG_BACKEND_DARKY)
  {
    g_player_interface->write_psg_register = darky_epsg1_write_register;
    g_player_interface->read_psg_register = darky_epsg1_read_register;
    g_player_interface->write_psg_register_1 = darky_epsg2_write_register;
    g_player_interface->read_psg_register_1 = darky_epsg2_read_register;
  }
  else
  {
    g_player_interface->write_psg_register = stub_write_register;
    g_player_interface->read_psg_register = stub_read_register;
    g_player_interface->write_psg_register_1 = stub_write_register;
    g_player_interface->read_psg_register_1 = stub_read_register;
  }
}

/* Bind every device class according to the current selection. Cheap and
 * idempotent, so it is simply redone after every declared audio type. */
static void player_host_bind_backends(void)
{
  player_host_bind_opl(g_audio_selection.opl_backend);
  player_host_bind_opll(g_audio_selection.opll_backend);
  player_host_bind_adpcm(g_audio_selection.adpcm_backend);
  player_host_bind_midi(g_audio_selection.midi_backend);
  player_host_bind_opm(g_audio_selection.opm_backend);
  player_host_bind_psg(g_audio_selection.psg_backend);
  player_host_bind_saa1099(g_audio_selection.saa1099_backend);
  player_host_bind_scc(g_audio_selection.scc_backend);
  player_host_bind_sid(g_audio_selection.sid_backend);
}

/* -------------------------------------------------------------------------
 * Selection handling
 * ---------------------------------------------------------------------- */

/* Filled by field name so struct reordering cannot silently swap devices */
static void player_host_fill_device_flags(PLAYER_HOST_AUDIO_DEVICE_FLAGS * const flags)
{
  flags->darky_available = g_msx_devices_availability.darky_available;
  flags->msx_audio_available = g_msx_devices_availability.msx_audio_available;
  flags->moonsound_available = g_msx_devices_availability.moonsound_available;
  flags->msx_midi_available = g_msx_devices_availability.msx_midi_available;
  flags->midi_pac_available = g_msx_devices_availability.midi_pac_available;
  flags->music_module_available = g_msx_devices_availability.music_module_available;
  flags->msx_music_available = g_msx_devices_availability.msx_music_available;
  flags->sfg_available = g_msx_devices_availability.sfg_available;
  flags->psg_available = g_msx_devices_availability.psg_available;
  flags->psg_2_available = g_msx_devices_availability.psg_2_available;
  flags->soundstar_available = g_msx_devices_availability.soundstar_available;
  flags->scc_available = g_msx_devices_availability.scc_available;
  flags->playsoniq_available = g_msx_devices_availability.playsoniq_available;
}

/* Once at startup, after MSX device detection */
void player_host_audio_init(void)
{
  player_host_fill_device_flags(&g_device_flags);
  player_host_audio_reset();
}

/*
 * No devices selected; OPL mode defaults to OPL4 and is only applied when the
 * overlay sets set_opl_mode. Drivers are not rebound here: that happens in
 * player_host_audio_bind_player_interface() once the next player is loaded.
 */
void player_host_audio_reset(void)
{
  g_audio_selection.opl_backend = OPL_BACKEND_NONE;
  g_audio_selection.opll_backend = OPLL_BACKEND_NONE;
  g_audio_selection.adpcm_backend = ADPCM_BACKEND_NONE;
  g_audio_selection.midi_backend = MIDI_BACKEND_NONE;
  g_audio_selection.opm_backend = OPM_BACKEND_NONE;
  g_audio_selection.psg_backend = PSG_BACKEND_NONE;
  g_audio_selection.saa1099_backend = SAA1099_BACKEND_NONE;
  g_audio_selection.scc_backend = SCC_BACKEND_NONE;
  g_audio_selection.sid_backend = SID_BACKEND_NONE;
  g_audio_selection.opl_mode = OPL_MODE_OPL4;
  g_audio_selection.set_opl_mode = false;
  g_audio_selection.expected_devices = 0;
  g_audio_selection.declared_types = 0;

  g_opl_stereo_active = false;
}

/*
 * Called by the player, possibly several times (one per device type it
 * supports). Selects the backend for that type and binds it immediately.
 * For a device class declared more than once, the last declaration wins.
 */
static void player_host_use_audio_type(AUDIO_TYPE type)
{
  page_mapping_restore_application_pages();

  g_opl_stereo_active = g_config.convert_to_stereo && (type == AUDIO_TYPE_OPL2);

  if(g_opl_stereo_active)
  {
    type = AUDIO_TYPE_OPL2_DUAL;
  }

  if ((uint8_t)type <= AUDIO_TYPE_SID)
    g_audio_selection.declared_types |= (uint16_t)1 << type;

  player_host_audio_configure_backend(type, &g_device_flags, &g_audio_selection);
  page_mapping_activate_player_pages();

  if (g_audio_selection.set_opl_mode)
  {
    /* One-shot request from the overlay */
    g_audio_selection.set_opl_mode = false;

    if (g_audio_selection.opl_backend == OPL_BACKEND_MOONSOUND)
    {
      moonsound_set_opl_mode(g_audio_selection.opl_mode);
    }
  }

  player_host_bind_backends();
}

/*
 * Called once by the host after the player has declared its devices. Shows
 * the devices that are in use; everything is already selected and bound.
 */
void player_host_audio_show_used_devices(void)
{
  dialog_show_used_devices(&g_audio_selection);
}

/*
 * Must be called after the player image has been loaded at PLAYER_BASE_ADDRESS.
 * Binds everything to the current selection (stubs after a reset).
 */
void player_host_audio_bind_player_interface(void)
{
  // Setup the interface so the player can indicated used audio types
  g_player_interface->use_audio_type = player_host_use_audio_type;

  // Bind the initial stubs
  player_host_bind_backends();
}