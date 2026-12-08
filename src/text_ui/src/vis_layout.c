/* vis_layout.c - maps the player's declared audio types to visualizer bar groups.
 *
 * Non-resident: only called from vis_init() while the application pages are mapped, and the
 * labels are only dereferenced inside vis_init() (page 1) too.  #pragma constseg keeps the
 * label strings out of resident memory.
 */

#pragma codeseg CODE_PAGE_1
#pragma constseg CODE_PAGE_1

#include <stdbool.h>
#include <stdint.h>

#include "vis_layout.h"
#include "vis_log.h"

#include "config.h"

static bool vis_has_type(const AUDIO_TYPE type)
{
  return (g_audio_selection.declared_types & ((uint32_t)1 << type)) != 0;
}

static void vis_add_group(vis_group_t *layout, uint8_t *count,
                          uint8_t first, uint8_t channels,
                          uint8_t style, const char *label, uint8_t chip_bit)
{
  layout[*count].first  = first;
  layout[*count].count  = channels;
  layout[*count].style  = style;
  layout[*count].label  = label;
  g_vis_log_mask |= (uint16_t)(1U << chip_bit);
  (*count)++;
}

uint8_t vis_build_layout(vis_group_t *layout)
{
  uint8_t count = 0;

  g_vis_log_mask = 0;   /* rebuild the mask from scratch: only chips that are on screen get logged */

  if (g_audio_selection.opl_backend != OPL_BACKEND_NONE &&
      (vis_has_type(AUDIO_TYPE_OPL1) ||
       vis_has_type(AUDIO_TYPE_OPL2) ||
       vis_has_type(AUDIO_TYPE_OPL2_DUAL) ||
       vis_has_type(AUDIO_TYPE_OPL3) ||
       vis_has_type(AUDIO_TYPE_OPL4_FM)))
  {
    const char *label = "OPL";
    uint8_t channels = (vis_has_type(AUDIO_TYPE_OPL2_DUAL) ||
                        vis_has_type(AUDIO_TYPE_OPL3) ||
                        vis_has_type(AUDIO_TYPE_OPL4_FM)) ? 18 : 9;

    if (vis_has_type(AUDIO_TYPE_OPL2_DUAL))
      label = g_audio_selection.opl2_stereo_converted ? "OPL2 -> 2x OPL2" : "2x OPL2";
    else if (vis_has_type(AUDIO_TYPE_OPL3))
      label = "OPL3";
    else if (vis_has_type(AUDIO_TYPE_OPL4_FM))
      label = "OPL4 FM";
    else if (vis_has_type(AUDIO_TYPE_OPL2))
      label = "OPL2";
    else if (vis_has_type(AUDIO_TYPE_OPL1))
      label = "OPL1";

    vis_add_group(layout, &count, VIS_OPL_BASE, channels, VIS_HOLLOW, label, VIS_LBL_OPL);
  }

  if (g_audio_selection.opll_backend != OPLL_BACKEND_NONE &&
      vis_has_type(AUDIO_TYPE_OPLL))
    vis_add_group(layout, &count, VIS_OPLL_BASE, 14, VIS_DITHER,
                  g_config.percussion_to_wave ? "OPLL+OPL4 WAVE" : "OPLL", VIS_LBL_OPLL);

  if (g_audio_selection.opm_backend != OPM_BACKEND_NONE &&
      vis_has_type(AUDIO_TYPE_OPM))
    vis_add_group(layout, &count, VIS_OPM_BASE, 8, VIS_DITHER, "OPM", VIS_LBL_OPM);

  if (g_audio_selection.opna_backend != OPNA_BACKEND_NONE &&
      vis_has_type(AUDIO_TYPE_OPNA))
  {
    /* 6 FM, 3 SSG, then 6 rhythm (ADPCM-A) + 1 ADPCM-B in one group */
    vis_add_group(layout, &count, VIS_OPNA_BASE,     6, VIS_DITHER, "OPN FM ", VIS_LBL_OPNA);
    vis_add_group(layout, &count, VIS_OPNA_BASE + 6, 3, VIS_SOLID,  "SSG",     VIS_LBL_OPNA);
    vis_add_group(layout, &count, VIS_OPNA_BASE + 9, 7, VIS_HOLLOW, "RHY+PCM", VIS_LBL_OPNA);
  }
 
  if (g_audio_selection.opl_backend == OPL_BACKEND_MOONSOUND &&
      vis_has_type(AUDIO_TYPE_OPL4_WAVE))
    vis_add_group(layout, &count, VIS_OPL4W_BASE, 24, VIS_SOLID, "OPL4 WAVE", VIS_LBL_OPL4W);

  if (g_audio_selection.psg_backend != PSG_BACKEND_NONE &&
      (vis_has_type(AUDIO_TYPE_PSG) ||
       vis_has_type(AUDIO_TYPE_PSG_DUAL)))
  {
    uint8_t channels = vis_has_type(AUDIO_TYPE_PSG_DUAL) ? 6 : 3;
    vis_add_group(layout, &count, VIS_PSG_BASE, channels, VIS_SOLID, "PSG", VIS_LBL_PSG);
  }

  if (g_audio_selection.scc_backend != SCC_BACKEND_NONE &&
      vis_has_type(AUDIO_TYPE_SCC))
    vis_add_group(layout, &count, VIS_SCC_BASE, 5, VIS_SOLID, "SCC", VIS_LBL_SCC);

  if (g_audio_selection.saa1099_backend != SAA1099_BACKEND_NONE &&
      vis_has_type(AUDIO_TYPE_SAA1099))
    vis_add_group(layout, &count, VIS_SAA_BASE, 6, VIS_SOLID, "SAA1099", VIS_LBL_SAA);

  if (g_audio_selection.sid_backend != SID_BACKEND_NONE &&
      (vis_has_type(AUDIO_TYPE_SID) ||
       vis_has_type(AUDIO_TYPE_SID_DUAL)))
  {
    uint8_t channels = vis_has_type(AUDIO_TYPE_SID_DUAL) ? 6 : 3;
    vis_add_group(layout, &count, VIS_SID_BASE, channels, VIS_SOLID,
                  channels == 6 ? "2x SID" : "SID", VIS_LBL_SID);
  }

  if (g_audio_selection.adpcm_backend != ADPCM_BACKEND_NONE &&
      vis_has_type(AUDIO_TYPE_ADPCM))
    vis_add_group(layout, &count, VIS_ADPCM_BASE, 1, VIS_SOLID, "ADPCM", VIS_LBL_ADPCM);

  if (g_audio_selection.midi_backend != MIDI_BACKEND_NONE &&
      vis_has_type(AUDIO_TYPE_MIDI))
    vis_add_group(layout, &count, VIS_MIDI_BASE, 16, VIS_SOLID, "EXT. MIDI", VIS_LBL_MIDI);

  return count;
}