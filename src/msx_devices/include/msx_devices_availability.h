#ifndef __MSX_DEVICES_AVAILABILITY
#define __MSX_DEVICES_AVAILABILITY

#include <stdbool.h>

typedef struct
{
  bool darky_available;
  bool makoto_available;
  bool midi_pac_available;
  bool moonsound_available;
  bool msx_audio_available;
  bool msx_midi_available;
  bool msx_music_available;
  bool music_module_available;
  bool playsoniq_available;
  bool psg_available;
  bool psg_2_available; /* True only when the second PSG is confirmed; otherwise unknown. */
  bool scc_available;
  bool sfg_available;
  bool soundstar_available;
} MSX_DEVICES_AVAILABILITY;

extern MSX_DEVICES_AVAILABILITY g_msx_devices_availability;

#endif /* __MSX_DEVICES_AVAILABILITY */