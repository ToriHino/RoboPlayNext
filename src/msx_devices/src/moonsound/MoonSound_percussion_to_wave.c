/*
 * MoonSound_percussion_to_wave.c - OPLL percussion mapped to OPL4 wave drums
 */

#pragma codeseg CODE_PAGE_1

#include <stdint.h>

#include "yrw801.h"

#include "moonsound/MoonSound.h"
#include "moonsound/MoonSound_percussion_to_wave.h"
#include "MoonSound_internal.h"

#define OPL4_WAIT_LD                                                                               \
  while (moonsound_status_reg & 0x02)                                                              \
    ;

#define OPL_WAVE_DRUM_VOLUME           8
#define NR_OF_PERCUSSION_TO_WAVE_DRUMS 5

static uint8_t g_prev_drums;
static uint8_t g_drum_att[NR_OF_PERCUSSION_TO_WAVE_DRUMS];

const YRW801_REGION_DATA g_fm_to_wave_drums[NR_OF_PERCUSSION_TO_WAVE_DRUMS] = {
    /* BASE DRUM */
    {0x23,
     0x23,
     {0x011, 4098, 100, 0, 0, 0x00, 0xea, 0x00, 0xf0, 0x16, 0x06,
      0x0}}, // YRW801: Accoustic Bass Drum

    /* SNARE DRUM*/
    {0x26,
     0x26,
     {0x0d1, 4298, 100, 0, 0, 0x00, 0xd6, 0x00, 0xf0, 0x05, 0x05, 0x0}}, // YRW801: Accoustic Snare

    /* TOM_TOM */
    {0x2f,
     0x2f,
     {0x0c7, 5185, 100, 2, 0, 0x00, 0xe0, 0x00, 0xf6, 0x17, 0x07, 0x0}}, // YRW801: LoW-Mid Tom

    /* TOP_CYMBAL */
    {0x34,
     0x34,
     {0x07a, 3009, 100, -2, 0, 0x00, 0xea, 0x00, 0xf2, 0x15, 0x05, 0x0}}, // YRW801: Chinese Cymbal

    /* HIGH HAT */
    {0x2a, 0x2a, {0x079, 6160, 100, 2, 0, 0x00, 0xe0, 0x00, 0xf5, 0x19, 0x09, 0x0}},
};

static void moonsound_drum_apply_volume(const uint8_t ch)
{
  uint16_t tl = OPL_WAVE_DRUM_VOLUME + ((uint16_t) g_drum_att[ch] << 3);
  if (tl > 127) tl = 127;
  moonsound_write_wave_register(0x50 + ch, (uint8_t) ((tl << 1) | 0x01));
}

/* Call from msx_music_write_register for OPLL regs 0x36-0x38 */
void moonsound_percussion_to_wave_volume(const uint8_t reg, const uint8_t value)
{
  switch (reg)
  {
  case 0x36:
    g_drum_att[0] = value & 0x0F; /* BD  */
    moonsound_drum_apply_volume(0);
    break;
  case 0x37:
    g_drum_att[4] = value >> 4;
    g_drum_att[1] = value & 0x0F; /* HH, SD */
    moonsound_drum_apply_volume(4);
    moonsound_drum_apply_volume(1);
    break;
  case 0x38:
    g_drum_att[2] = value >> 4;
    g_drum_att[3] = value & 0x0F; /* TOM, TCY */
    moonsound_drum_apply_volume(2);
    moonsound_drum_apply_volume(3);
    break;
  }
}

void moonsound_percussion_to_wave_init(void)
{
  g_prev_drums = 0;
  for (uint8_t ch = 0; ch < NR_OF_PERCUSSION_TO_WAVE_DRUMS; ch++)
  {
    g_drum_att[ch] = 0;
    moonsound_write_wave_register(0x68 + ch, 0); /* key off */
    moonsound_write_wave_register(0x20 + ch, g_fm_to_wave_drums[ch].wave_data.tone >> 8);
    moonsound_write_wave_register(0x08 + ch, g_fm_to_wave_drums[ch].wave_data.tone & 0xff);
    OPL4_WAIT_LD
    moonsound_write_wave_register(0x38 + ch, 0); /* octave 0, fnum 0 */
    moonsound_drum_apply_volume(ch);
    moonsound_write_wave_register(0x98 + ch, g_fm_to_wave_drums[ch].wave_data.reg_attack_decay1);
    moonsound_write_wave_register(0xB0 + ch, g_fm_to_wave_drums[ch].wave_data.reg_level_decay2);
    moonsound_write_wave_register(0xC8 + ch,
                                  g_fm_to_wave_drums[ch].wave_data.reg_release_correction);
    moonsound_write_wave_register(0xE0 + ch, g_fm_to_wave_drums[ch].wave_data.reg_tremolo);
  }
}

void moonsound_write_percussion_to_wave(const uint8_t value)
{
  static const uint8_t opl_drum_bits[NR_OF_PERCUSSION_TO_WAVE_DRUMS] = {0x10, 0x08, 0x04, 0x02,
                                                                        0x01};

  const uint8_t drums     = (value & 0x20) ? (value & 0x1F) : 0; /* rhythm mode gates the bits */
  const uint8_t triggered = drums & (uint8_t) ~g_prev_drums;     /* rising edges only */
  g_prev_drums            = drums;

  if (!triggered) return;

  for (uint8_t ch = 0; ch < NR_OF_PERCUSSION_TO_WAVE_DRUMS; ch++)
  {
    if (triggered & opl_drum_bits[ch])
    {
      moonsound_write_wave_register(0x68 + ch, 0);    /* restart the sample */
      moonsound_write_wave_register(0x68 + ch, 0x80); /* key on, pan centre */
    }
  }
}
