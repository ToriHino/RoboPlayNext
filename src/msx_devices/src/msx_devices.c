/* 
 * MSX devices related functions
 *
 * This code ends up in page 1 and can be swapped out
 */

#pragma codeseg CODE_PAGE_1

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

#include "msx_devices.h"

typedef bool (*device_present_fn)(void);
typedef void (*device_reset_fn)(void);

typedef struct
{
  device_present_fn present;
  device_reset_fn reset;
  bool *available;
} PROBE_DEVICE_ENTRY;

typedef struct
{
  device_reset_fn reset;
  bool *available;
} RESET_DEVICE_ENTRY;

/* ------------------------------------------------------------------ */
/* Scan for available MSX devices and reset them if present.          */
/* ------------------------------------------------------------------ */
void msx_devices_probe_and_reset(MSX_DEVICES_AVAILABILITY * const availability)
{
  if (!availability)
  {
    return;
  }

  PROBE_DEVICE_ENTRY devices[] =
  {
    { darky_present, darky_reset, &availability->darky_available },
    { midi_pac_present, midi_pac_reset, &availability->midi_pac_available },
    { moonsound_present, moonsound_reset, &availability->moonsound_available },
    { msx_audio_present, msx_audio_reset, &availability->msx_audio_available },
    { msx_midi_present, msx_midi_reset, &availability->msx_midi_available },
    { msx_music_present, msx_music_reset, &availability->msx_music_available },
    { music_module_present, music_module_reset, &availability->music_module_available },
    { playsoniq_present, playsoniq_reset, &availability->playsoniq_available },
    { scc_present, scc_reset, &availability->scc_available },
    { psg_present, psg_reset, &availability->psg_available },
    { psg_2_present, psg_2_reset, &availability->psg_2_available },
    { sfg_present, sfg_reset, &availability->sfg_available },
    { soundstar_present, soundstar_reset, &availability->soundstar_available }
  };

  for (uint8_t i = 0; i < (sizeof(devices) / sizeof(devices[0])); i++)
  {
    *devices[i].available = devices[i].present();
  }

  msx_devices_reset(availability);
}

/* ------------------------------------------------------------------ */
/* Reset all detected MSX devices                                     */
/* ------------------------------------------------------------------ */
void msx_devices_reset(MSX_DEVICES_AVAILABILITY * const availability)
{
  if (!availability)
  {
    return;
  }

  RESET_DEVICE_ENTRY devices[] =
  {
    { darky_reset, &availability->darky_available },
    { midi_pac_reset, &availability->midi_pac_available },
    { moonsound_reset, &availability->moonsound_available },
    { msx_audio_reset, &availability->msx_audio_available },
    { msx_midi_reset, &availability->msx_midi_available },
    { msx_music_reset, &availability->msx_music_available },
    { music_module_reset, &availability->music_module_available },
    { playsoniq_reset, &availability->playsoniq_available },
    { scc_reset, &availability->scc_available },
    { psg_reset, &availability->psg_available },
    { sfg_reset, &availability->sfg_available },
    { soundstar_reset, &availability->soundstar_available }
  };

  // Reset other detected devices
  for (uint8_t i = 0; i < (sizeof(devices) / sizeof(devices[0])); i++)
  {
    if (*devices[i].available)
    {
      devices[i].reset();
    }
  }
}
