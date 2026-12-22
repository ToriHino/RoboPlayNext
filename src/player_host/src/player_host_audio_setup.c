/*
 * player_host_audio_setup.c - Host audio initialization and reset.
 *
 * Kept separate from player_host_audio.c: these are only called at startup
 * and when a player goes away, so they live in CODE_PAGE_1.
 */

#pragma codeseg CODE_PAGE_1

#include "player_interface.h"

#include "moonsound/MoonSound.h"
#include "moonsound/MoonSound_percussion_to_wave.h"

#include "msx_devices_availability.h"

#include "player_host_audio_backend.h"
#include "player_host_audio.h"
#include "player_host_audio_internal.h"

/* Filled by field name so struct reordering cannot silently swap devices */
static void player_host_fill_device_flags(PLAYER_HOST_AUDIO_DEVICE_FLAGS *const flags)
{
  flags->darky_available        = g_msx_devices_availability.darky_available;
  flags->makoto_available       = g_msx_devices_availability.makoto_available;
  flags->msx_audio_available    = g_msx_devices_availability.msx_audio_available;
  flags->moonsound_available    = g_msx_devices_availability.moonsound_available;
  flags->msx_midi_available     = g_msx_devices_availability.msx_midi_available;
  flags->midi_pac_available     = g_msx_devices_availability.midi_pac_available;
  flags->music_module_available = g_msx_devices_availability.music_module_available;
  flags->msx_music_available    = g_msx_devices_availability.msx_music_available;
  flags->sfg_available          = g_msx_devices_availability.sfg_available;
  flags->psg_available          = g_msx_devices_availability.psg_available;
  flags->psg_2_available        = g_msx_devices_availability.psg_2_available;
  flags->soundstar_available    = g_msx_devices_availability.soundstar_available;
  flags->scc_available          = g_msx_devices_availability.scc_available;
  flags->playsoniq_available    = g_msx_devices_availability.playsoniq_available;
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

  g_audio_selection.opl_backend           = OPL_BACKEND_NONE;
  g_audio_selection.opll_backend          = OPLL_BACKEND_NONE;
  g_audio_selection.adpcm_backend         = ADPCM_BACKEND_NONE;
  g_audio_selection.midi_backend          = MIDI_BACKEND_NONE;
  g_audio_selection.opm_backend           = OPM_BACKEND_NONE;
  g_audio_selection.opna_backend          = OPNA_BACKEND_NONE;
  g_audio_selection.psg_backend           = PSG_BACKEND_NONE;
  g_audio_selection.saa1099_backend       = SAA1099_BACKEND_NONE;
  g_audio_selection.scc_backend           = SCC_BACKEND_NONE;
  g_audio_selection.sid_backend           = SID_BACKEND_NONE;
  g_audio_selection.opl_mode              = OPL_MODE_OPL4;
  g_audio_selection.set_opl_mode          = false;
  g_audio_selection.declared_types        = 0;
  g_audio_selection.opl2_stereo_converted = false;

  g_opl_stereo_active = false;
  g_opl_force_pan     = false;
}