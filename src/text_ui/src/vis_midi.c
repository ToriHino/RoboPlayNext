#pragma codeseg CODE_PAGE_1

#include "visualizer.h"
#include "vis_hooks.h"

static uint8_t midi_cnt[16];          /* notes held per channel */
static uint8_t midi_vol[16];          /* CC7 */
static uint8_t st, d1, have, sysex;   /* running status, first data byte, data bytes seen, in SysEx */

void vis_midi(uint8_t b)
{
    uint8_t ch, slot;

    if (b & 0x80) {
        if (b >= 0xF8) return;
        sysex = (b == 0xF0);
        st = (b < 0xF0) ? b : 0;            /* system common cancels running status */
        have = 0;
        return;
    }

    if (!st) return;                         /* data byte of SysEx or system common: ignore */
    if ((st & 0xE0) == 0xC0) return;         /* program change / channel pressure: one data byte, nothing to show */

    if (!have) { d1 = b; have = 1; return; }
    have = 0;                                /* running status: next data byte starts a new message */

    ch = st & 15;
    slot = VIS_MIDI_BASE + ch;

    switch (st & 0xF0) {
    case 0x90:
        if (b) {
            if (midi_cnt[ch] < 255) midi_cnt[ch]++;
            vis_trigger(slot, (uint8_t)(((uint16_t)b * midi_vol[ch]) >> 6));   /* 127*127>>6 = 252 */
            break;
        }
        /* velocity 0 = note off */
    case 0x80:
        if (midi_cnt[ch] && --midi_cnt[ch] == 0) vis_release(slot);
        break;
    case 0xB0:
        if (d1 == 7) midi_vol[ch] = b;
        else if (d1 == 120 || d1 == 123) { midi_cnt[ch] = 0; vis_release(slot); }   /* all sound / notes off */
        break;
    }
}

void vis_midi_reset(void)
{
    uint8_t i;
    for (i = 0; i < 16; i++) { midi_cnt[i] = 0; midi_vol[i] = 100; }
    st = d1 = have = sysex = 0;
}