/*
 * player_host_audio_backend.c - Configuration of audio backend to be used
 *
 */

#pragma codeseg CODE_PAGE_1

#include "player_interface.h"

#include "moonsound/MoonSound.h"
#include "player_host_audio_types.h"

static void player_host_select_opl_backend(const AUDIO_TYPE type, const PLAYER_HOST_AUDIO_DEVICE_FLAGS * const flags, PLAYER_HOST_AUDIO_SELECTION * const selection)
{
  switch (type)
  {
    case AUDIO_TYPE_OPL1:
      if (flags->msx_audio_available)
      {
        selection->opl_backend = OPL_BACKEND_MSX_AUDIO;
        selection->set_opl_mode = false;
      }
      else if (flags->moonsound_available)
      {
        selection->opl_backend = OPL_BACKEND_MOONSOUND;
        selection->opl_mode = OPL_MODE_OPL2;
        selection->set_opl_mode = true;
      }
      else
      {
        selection->opl_backend = OPL_BACKEND_NONE;
        selection->set_opl_mode = false;
      }
      break;
    case AUDIO_TYPE_OPL2:
      if (flags->moonsound_available)
      {
        selection->opl_backend = OPL_BACKEND_MOONSOUND;
        selection->opl_mode = OPL_MODE_OPL2;
        selection->set_opl_mode = true;
      }
      else if (flags->msx_audio_available)
      {
        selection->opl_backend = OPL_BACKEND_MSX_AUDIO;
        selection->set_opl_mode = false;
      }
      else
      {
        selection->opl_backend = OPL_BACKEND_NONE;
        selection->set_opl_mode = false;
      }
      break;
    case AUDIO_TYPE_OPL2_DUAL:
    case AUDIO_TYPE_OPL3:
      if (flags->moonsound_available)
      {
        selection->opl_backend = OPL_BACKEND_MOONSOUND;
        selection->opl_mode = OPL_MODE_OPL3;
        selection->set_opl_mode = true;
      }
      else
      {
        selection->opl_backend = OPL_BACKEND_NONE;
        selection->set_opl_mode = false;
      }
      break;
    case AUDIO_TYPE_OPL4_FM:
    case AUDIO_TYPE_OPL4_WAVE:
      if (flags->moonsound_available)
      {
        selection->opl_backend = OPL_BACKEND_MOONSOUND;
        selection->opl_mode = OPL_MODE_OPL4;
        selection->set_opl_mode = true;
      }
      else
      {
        selection->opl_backend = OPL_BACKEND_NONE;
        selection->set_opl_mode = false;
      }
      break;
    default:
      break;
  }
}

static void player_host_select_adpcm_backend(const PLAYER_HOST_AUDIO_DEVICE_FLAGS * const flags, PLAYER_HOST_AUDIO_SELECTION * const selection)
{
  if(flags->msx_audio_available)
  {
    selection->adpcm_backend = ADPCM_BACKEND_MSX_AUDIO;
  }
  else if (flags->moonsound_available)
  {
    selection->adpcm_backend = ADPCM_BACKEND_MOONSOUND;
  }
  else
  {
    selection->adpcm_backend = ADPCM_BACKEND_NONE;
  }
}

static void player_host_select_midi_backend(const PLAYER_HOST_AUDIO_DEVICE_FLAGS * const flags, PLAYER_HOST_AUDIO_SELECTION * const selection)
{
  if (flags->msx_midi_available)
  {
    selection->midi_backend = MIDI_BACKEND_MSX_MIDI;
  }
  else if (flags->midi_pac_available)
  {
    selection->midi_backend = MIDI_BACKEND_MIDI_PAC;
  }
  else if (flags->music_module_available)
  {
    selection->midi_backend = MIDI_BACKEND_MUSIC_MODULE;
  }
  else
  {
    selection->midi_backend = MIDI_BACKEND_NONE;
  }
}

static void player_host_select_opm_backend(const PLAYER_HOST_AUDIO_DEVICE_FLAGS * const flags, PLAYER_HOST_AUDIO_SELECTION * const selection)
{
  selection->opm_backend = flags->sfg_available ? OPM_BACKEND_SFG : OPM_BACKEND_NONE;
}

static void player_host_select_opna_backend(const PLAYER_HOST_AUDIO_DEVICE_FLAGS * const flags, PLAYER_HOST_AUDIO_SELECTION * const selection)
{
  selection->opna_backend = flags->makoto_available ? OPNA_BACKEND_MAKOTO : OPNA_BACKEND_NONE;
}

static void player_host_select_psg_backend(const AUDIO_TYPE type, const PLAYER_HOST_AUDIO_DEVICE_FLAGS * const flags, PLAYER_HOST_AUDIO_SELECTION * const selection)
{
  if (flags->darky_available)
  {
    selection->psg_backend = PSG_BACKEND_DARKY;
  }
  else if (type == AUDIO_TYPE_PSG && flags->makoto_available)
  {
    selection->psg_backend = PSG_BACKEND_MAKOTO;
  }
  else
  {
    // Since PSG is always present and second PSG not always detectable, do not use the PSG flags
    selection->psg_backend = (type == AUDIO_TYPE_PSG_DUAL) ? PSG_BACKEND_DUAL : PSG_BACKEND_SINGLE;
  }
}

static void player_host_select_saa1099_backend(const PLAYER_HOST_AUDIO_DEVICE_FLAGS * const flags, PLAYER_HOST_AUDIO_SELECTION * const selection)
{
  selection->saa1099_backend = flags->soundstar_available ? SAA1099_BACKEND_SOUNDSTAR : SAA1099_BACKEND_NONE;
}

static void player_host_select_scc_backend(const PLAYER_HOST_AUDIO_DEVICE_FLAGS * const flags, PLAYER_HOST_AUDIO_SELECTION * const selection)
{
  selection->scc_backend = flags->scc_available ? SCC_BACKEND_KONAMI : SCC_BACKEND_NONE;
}

static void player_host_select_sid_backend(const PLAYER_HOST_AUDIO_DEVICE_FLAGS * const flags, PLAYER_HOST_AUDIO_SELECTION * const selection)
{
  if (flags->playsoniq_available)
  {
    selection->sid_backend = SID_BACKEND_PLAYSONIQ;
  }
  else if (flags->moonsound_available)
  {
    /* No real SID: emulate it on the OPL4 FM section (MoonSound_sid.c) */
    selection->sid_backend = SID_BACKEND_MOONSOUND;
  }
  else
  {
    selection->sid_backend = SID_BACKEND_NONE;
  }
}

static void player_host_mark_missing_device(const AUDIO_TYPE type, PLAYER_HOST_AUDIO_SELECTION * const selection)
{
  uint16_t expected_device = 0;

  switch (type)
  {
    case AUDIO_TYPE_OPL1:
      if (selection->opl_backend == OPL_BACKEND_NONE)
        expected_device = PLAYER_HOST_AUDIO_EXPECT_MSX_AUDIO;
      break;
    case AUDIO_TYPE_ADPCM:
      if (selection->adpcm_backend == ADPCM_BACKEND_NONE)
        expected_device = PLAYER_HOST_AUDIO_EXPECT_MSX_AUDIO;
      break;
    case AUDIO_TYPE_MIDI:
      if (selection->midi_backend == MIDI_BACKEND_NONE)
        expected_device = PLAYER_HOST_AUDIO_EXPECT_MSX_MIDI;
      break;
    case AUDIO_TYPE_OPL2:
    case AUDIO_TYPE_OPL2_DUAL:
    case AUDIO_TYPE_OPL3:
    case AUDIO_TYPE_OPL4_FM:
    case AUDIO_TYPE_OPL4_WAVE:
      if (selection->opl_backend == OPL_BACKEND_NONE)
        expected_device = PLAYER_HOST_AUDIO_EXPECT_MOONSOUND;
      break;
    case AUDIO_TYPE_OPLL:
      if (selection->opll_backend == OPLL_BACKEND_NONE)
        expected_device = PLAYER_HOST_AUDIO_EXPECT_MSX_MUSIC;
      break;
    case AUDIO_TYPE_OPM:
      if (selection->opm_backend == OPM_BACKEND_NONE)
        expected_device = PLAYER_HOST_AUDIO_EXPECT_SFG;
      break;
    case AUDIO_TYPE_SAA1099:
      if (selection->saa1099_backend == SAA1099_BACKEND_NONE)
        expected_device = PLAYER_HOST_AUDIO_EXPECT_SOUNDSTAR;
      break;
    case AUDIO_TYPE_SCC:
      if (selection->scc_backend == SCC_BACKEND_NONE)
        expected_device = PLAYER_HOST_AUDIO_EXPECT_SCC;
      break;
    case AUDIO_TYPE_SID:
    case AUDIO_TYPE_SID_DUAL:
      if (selection->sid_backend == SID_BACKEND_NONE)
        expected_device = PLAYER_HOST_AUDIO_EXPECT_PLAYSONIQ;
      break;
    default:
      break;
  }

  selection->expected_devices |= expected_device;
}

/*
 * The OPL4 wave section, which MoonSound uses to play ADPCM samples, only works
 * in OPL4 mode. When MoonSound is also the OPL backend, the lower mode that
 * was chosen for its FM part (OPL2 for an OPL1/OPL2 player, OPL3 for an OPL3 or
 * dual OPL2 player) is replaced by OPL4 mode, a superset of those modes. This runs
 * after every declaration, because the player may declare ADPCM before or after
 * its OPL type. If MoonSound is only used for ADPCM, the host sets the mode when
 * it binds the ADPCM backend.
 */
static void player_host_apply_adpcm_mode(PLAYER_HOST_AUDIO_SELECTION * const selection)
{
  if (selection->adpcm_backend == ADPCM_BACKEND_MOONSOUND &&
      selection->opl_backend == OPL_BACKEND_MOONSOUND &&
      selection->opl_mode != OPL_MODE_OPL4)
  {
    selection->opl_mode = OPL_MODE_OPL4;
    selection->set_opl_mode = true;
  }
}

void player_host_audio_configure_backend(const AUDIO_TYPE type, const PLAYER_HOST_AUDIO_DEVICE_FLAGS * const flags, PLAYER_HOST_AUDIO_SELECTION * const selection)
{
  switch (type)
  {
    case AUDIO_TYPE_ADPCM:
      player_host_select_adpcm_backend(flags, selection);
      break;
    case AUDIO_TYPE_MIDI:
      player_host_select_midi_backend(flags, selection);
      break;
    case AUDIO_TYPE_OPL1:
    case AUDIO_TYPE_OPL2:
    case AUDIO_TYPE_OPL2_DUAL:
    case AUDIO_TYPE_OPL3:
    case AUDIO_TYPE_OPL4_FM:
    case AUDIO_TYPE_OPL4_WAVE:
      player_host_select_opl_backend(type, flags, selection);
      break;
    case AUDIO_TYPE_OPLL:
      selection->opll_backend = flags->msx_music_available ? OPLL_BACKEND_MSX_MUSIC : OPLL_BACKEND_NONE;
      break;
    case AUDIO_TYPE_OPM:
      player_host_select_opm_backend(flags, selection);
      break;
    case AUDIO_TYPE_OPNA:
      player_host_select_opna_backend(flags, selection);
      break;
    case AUDIO_TYPE_PSG:
    case AUDIO_TYPE_PSG_DUAL:
      player_host_select_psg_backend(type, flags, selection);
      break;
    case AUDIO_TYPE_SAA1099:
      player_host_select_saa1099_backend(flags, selection);
      break;
    case AUDIO_TYPE_SCC:
      player_host_select_scc_backend(flags, selection);
      break;
    case AUDIO_TYPE_SID:
    case AUDIO_TYPE_SID_DUAL:
      player_host_select_sid_backend(flags, selection);
      break;
    default:
      break;
  }

  player_host_apply_adpcm_mode(selection);
  player_host_mark_missing_device(type, selection);
}