#include "player_interface.h"

#include "darky/Darky.h"
#include "makoto/Makoto.h"
#include "midi_pac/MIDI-PAC.h"
#include "moonsound/MoonSound.h"
#include "moonsound/MoonSound_percussion_to_wave.h"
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
static bool g_opl_force_pan = false;    /* OPL1/OPL2 player on MoonSound: set the 0xC0-0xC8 pan bits */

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

static void stub_adpcm_sample_table(const uint16_t * const start_stop, const uint8_t count)
{
  (void)start_stop;
  (void)count;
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
  msx_audio_read_status_register,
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

/* OPL1/OPL2 player on the OPL4 FM section: same as above, with the pan bits forced */
static const HOST_OPL_OPS g_opl_ops_moonsound_opl2 =
{
  moonsound_write_fm_opl2,
  moonsound_read_fm_register_array_0,
  moonsound_write_fm_register_array_1,
  moonsound_read_fm_register_array_1,
  moonsound_read_status_register,
  moonsound_write_wave_register,
  moonsound_read_wave_register,
  moonsound_write_wave_data,
  moonsound_wait_for_wave_load
};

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
      if (g_opl_stereo_active)
        ops = &g_opl_ops_moonsound_stereo;
      else if (g_opl_force_pan)
        ops = &g_opl_ops_moonsound_opl2;
      else
        ops = &g_opl_ops_moonsound;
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
    if(g_config.percussion_to_wave && g_msx_devices_availability.moonsound_available)
      g_player_interface->write_opll_fm_register = msx_music_write_register_with_wave;
    else
      g_player_interface->write_opll_fm_register = msx_music_write_register;
  }
  else
  {
    g_player_interface->write_opll_fm_register = stub_write_register;
  }
}

/*
 * The MoonSound ADPCM load-time code (decoding, RAM headers) is built into
 * CODE_PAGE_1, so the page has to be mapped while it runs. The player only
 * calls these while loading, never during playback.
 */
static void player_host_moonsound_adpcm_write_data(const uint8_t * const data, const uint16_t size)
{
  page_mapping_restore_application_pages();
  moonsound_write_adpcm_data(data, size);
  page_mapping_activate_player_pages();
}

/*
 * The sample table lives in the player's memory, which is not mapped while the
 * application pages are active, so it is copied to host memory before the page
 * switch. The size matches the number of RAM header slots of the MoonSound driver
 * (MOONSOUND_ADPCM_HEADER_SLOTS); longer tables are cut off there as well.
 */
#define HOST_ADPCM_TABLE_MAX 32

static uint16_t g_adpcm_table_copy[2 * HOST_ADPCM_TABLE_MAX];

static void player_host_moonsound_adpcm_sample_table(const uint16_t * const start_stop, const uint8_t count)
{
  const uint8_t n = (count > HOST_ADPCM_TABLE_MAX) ? HOST_ADPCM_TABLE_MAX : count;

  for (uint8_t i = 0; i < 2 * n; i++)
  {
    g_adpcm_table_copy[i] = start_stop[i];
  }

  page_mapping_restore_application_pages();
  moonsound_set_adpcm_sample_table(g_adpcm_table_copy, n);
  page_mapping_activate_player_pages();
}

static void player_host_bind_adpcm(const ADPCM_BACKEND backend)
{
  if (backend == ADPCM_BACKEND_MSX_AUDIO)
  {
    g_player_interface->write_adpcm_register = msx_audio_write_adpcm;
    g_player_interface->write_adpcm_data = msx_audio_write_adpcm_data;
    /* The Y8950 takes start/stop from its registers on every trigger */
    g_player_interface->set_adpcm_sample_table = stub_adpcm_sample_table;
  }
  else if (backend == ADPCM_BACKEND_MOONSOUND)
  {
    /* Y8950-style ADPCM emulated on an OPL4 wave channel. Also drops the
     * cached headers: wave RAM may have been reused by a previous player. */
    moonsound_adpcm_reset();

    /* When MoonSound is only used for ADPCM, nobody else switches the chip
     * to OPL4 mode (that happens for the OPL backend only), and the wave
     * section is not usable before that. If MoonSound is also the OPL
     * backend, the mode requested for it is left alone. */
    if (g_audio_selection.opl_backend != OPL_BACKEND_MOONSOUND)
    {
      moonsound_set_opl_mode(OPL_MODE_OPL4);
    }

    g_player_interface->write_adpcm_register = moonsound_write_adpcm;
    g_player_interface->write_adpcm_data = player_host_moonsound_adpcm_write_data;
    g_player_interface->set_adpcm_sample_table = player_host_moonsound_adpcm_sample_table;
  }
  else
  {
    g_player_interface->write_adpcm_register = stub_write_register;
    g_player_interface->write_adpcm_data = stub_write_data;
    g_player_interface->set_adpcm_sample_table = stub_adpcm_sample_table;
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
  }
  else
  {
    g_player_interface->write_saa1099_register = stub_write_register;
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
  else if (backend == SID_BACKEND_MOONSOUND)
  {
    /* No real SID: the register writes are converted to OPL4 FM (+ wave drums) */
    g_player_interface->write_sid_register = moonsound_write_sid_register_stub;
    g_player_interface->read_sid_register = moonsound_read_sid_register_stub;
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
  else if(backend == PSG_BACKEND_MAKOTO)
  {
    g_player_interface->write_psg_register = makoto_write_ssg_register;
    g_player_interface->read_psg_register = makoto_read_ssg_register;
    g_player_interface->write_psg_register_1 = stub_write_register;
    g_player_interface->read_psg_register_1 = stub_read_register;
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
  flags->makoto_available = g_msx_devices_availability.makoto_available;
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
  /* Don't leave SID notes hanging on the OPL4 when the player goes away */
  if (g_audio_selection.sid_backend == SID_BACKEND_MOONSOUND)
  {
    moonsound_sid_silence();
  }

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
  g_audio_selection.opl2_stereo_converted = false;

  g_opl_stereo_active = false;
  g_opl_force_pan = false;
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

  /* Only OPL1/OPL2 players leave the pan bits clear; later declarations of other
   * device types must not undo this, the flag is cleared in player_host_audio_reset() */
  if (type == AUDIO_TYPE_OPL1 || type == AUDIO_TYPE_OPL2)
    g_opl_force_pan = true;

  if(g_opl_stereo_active)
  {
    g_audio_selection.opl2_stereo_converted = true;
    type = AUDIO_TYPE_OPL2_DUAL;

    moonsound_write_fm_register_array_1(OPL_REG_CONNECTION_SELECT, 0);
    moonsound_stereo_init();
  }

  if(g_config.percussion_to_wave)
    moonsound_percussion_to_wave_init();

  if ((uint8_t)type <= AUDIO_TYPE_SID_DUAL)
    g_audio_selection.declared_types |= (uint16_t)1 << type;

  player_host_audio_configure_backend(type, &g_device_flags, &g_audio_selection);

    /* One-time setup of the SID emulation: not done in player_host_bind_sid(),
   * because binding is repeated after every declared audio type. It sets the
   * OPL4 mode itself, so a set_opl_mode request is not needed for SID. */
  if ((type == AUDIO_TYPE_SID || type == AUDIO_TYPE_SID_DUAL) &&
      g_audio_selection.sid_backend == SID_BACKEND_MOONSOUND)
  {
    g_audio_selection.opl_mode = OPL_MODE_OPL4;
    moonsound_sid_reset();
  }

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