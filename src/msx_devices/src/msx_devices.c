/*
 * MSX devices related functions
 *
 */

#pragma codeseg CODE_PAGE_1

#include "darky/Darky.h"
#include "makoto/Makoto.h"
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
  bool             *available;
} PROBE_DEVICE_ENTRY;

typedef struct
{
  device_reset_fn reset;
  bool           *available;
} RESET_DEVICE_ENTRY;

/* ------------------------------------------------------------------ */
/* Scan for available MSX devices.                                    */
/* ------------------------------------------------------------------ */
void msx_devices_probe(MSX_DEVICES_AVAILABILITY *const availability)
{
  if (!availability)
  {
    return;
  }

  PROBE_DEVICE_ENTRY devices[] = {{darky_present, &availability->darky_available},
                                  {makoto_present, &availability->makoto_available},
                                  {midi_pac_present, &availability->midi_pac_available},
                                  {moonsound_present, &availability->moonsound_available},
                                  {msx_audio_present, &availability->msx_audio_available},
                                  {msx_midi_present, &availability->msx_midi_available},
                                  {msx_music_present, &availability->msx_music_available},
                                  {music_module_present, &availability->music_module_available},
                                  {playsoniq_present, &availability->playsoniq_available},
                                  {scc_present, &availability->scc_available},
                                  {psg_present, &availability->psg_available},
                                  {psg_2_present, &availability->psg_2_available},
                                  {sfg_present, &availability->sfg_available},
                                  {soundstar_present, &availability->soundstar_available}};

  for (uint8_t i = 0; i < (sizeof(devices) / sizeof(devices[0])); i++)
  {
    *devices[i].available = devices[i].present();
  }
}

/* ------------------------------------------------------------------ */
/* Reset all detected MSX devices                                     */
/* ------------------------------------------------------------------ */
void msx_devices_reset(MSX_DEVICES_AVAILABILITY *const availability)
{
  if (!availability)
  {
    return;
  }

  psg_2_reset();

  RESET_DEVICE_ENTRY devices[] = {{darky_reset, &availability->darky_available},
                                  {makoto_reset, &availability->makoto_available},
                                  {midi_pac_reset, &availability->midi_pac_available},
                                  {moonsound_reset, &availability->moonsound_available},
                                  {msx_audio_reset, &availability->msx_audio_available},
                                  {msx_midi_reset, &availability->msx_midi_available},
                                  {msx_music_reset, &availability->msx_music_available},
                                  {music_module_reset, &availability->music_module_available},
                                  {playsoniq_reset, &availability->playsoniq_available},
                                  {scc_reset, &availability->scc_available},
                                  {psg_reset, &availability->psg_available},
                                  {sfg_reset, &availability->sfg_available},
                                  {soundstar_reset, &availability->soundstar_available}};

  // Reset other detected devices
  for (uint8_t i = 0; i < (sizeof(devices) / sizeof(devices[0])); i++)
  {
    if (*devices[i].available)
    {
      devices[i].reset();
    }
  }
}
