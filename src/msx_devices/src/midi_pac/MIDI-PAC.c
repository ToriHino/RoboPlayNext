/*
 * MIDI-PAC.c - Driver for the MIDI-PAC by WORP3 and SuperSoniqs.
 *
 * MIDI-PAC is an expansion for MSX computers, intended to play PSG and MSX-MUSIC over MIDI.
 * Next to that it can also drive MIDI devices in direct mode.
 */

#include "msx_devices_availability.h"

#include "vis_hooks.h"
#include "io_timing.h"

#include "midi_pac/MIDI-PAC.h"
#include "MIDI-PAC_internal.h"

#define MIDI_PAC_REG_DATA_OUT 0xEE

/*
 * Minimum time between selecting a register (OUT to port 0x7C) and the
 * following access: 24 clock cycles of 3.58 MHz = 6.7 us. The original
 * MIDI-PAC player source waits this out to overcome turbo R speed.
 */
#define MIDI_PAC_NS_AFTER_SELECT    6705UL
#define MIDI_PAC_TICKS_AFTER_SELECT IO_TICKS_FROM_NS(MIDI_PAC_NS_AFTER_SELECT) /* 3 */

/* Z80 mode: loops of io_z80_delay(). The call overhead alone (~30 T-states)
   already covers the 24 clock cycles. */
#define MIDI_PAC_Z80_LOOPS_AFTER_SELECT 0

static IO_DELAY g_midi_pac_delay;

void midi_pac_select_register_internal(const uint8_t address)
{
  midi_pac_register_address = address;

  /* The next access follows immediately, so there is nothing to overlap with:
     the delay is paid right here. Requires io_timing_init() to have run
     (call it from midi_pac_present). */
  if (io_timing_has_timer())
  {
    io_delay_start(&g_midi_pac_delay, MIDI_PAC_TICKS_AFTER_SELECT);
    io_delay_wait(&g_midi_pac_delay);
  }
  else
  {
    io_z80_delay(MIDI_PAC_Z80_LOOPS_AFTER_SELECT);
  }
}

void midi_pac_send_byte_internal(const uint8_t data)
{
  VIS_MIDI(data);

  while (midi_pac_readback & 0x01)
    ;

  midi_pac_select_register_internal(MIDI_PAC_REG_DATA_OUT);
  uint8_t handshake      = midi_pac_readback & 0x02;
  midi_pac_register_data = data;
  while ((midi_pac_readback & 0x02) == handshake)
  {
  }
}

/* ------------------------------------------------------------------ */
/* Send a single byte of MIDI data to the MIDI-PAC device.            */
/* ------------------------------------------------------------------ */
void midi_pac_send_data_1(uint8_t data)
{
  if (!g_msx_devices_availability.midi_pac_available)
  {
    return;
  }

  midi_pac_send_byte_internal(data);
}

/* ------------------------------------------------------------------ */
/* Send two bytes of MIDI data to the MIDI-PAC device.               */
/* ------------------------------------------------------------------ */
void midi_pac_send_data_2(uint8_t data_1, uint8_t data_2)
{
  midi_pac_send_data_1(data_1);
  midi_pac_send_data_1(data_2);
}

/* ------------------------------------------------------------------ */
/* Send three bytes of MIDI data to the MIDI-PAC device.             */
/* ------------------------------------------------------------------ */
void midi_pac_send_data_3(uint8_t data_1, uint8_t data_2, uint8_t data_3)
{
  midi_pac_send_data_1(data_1);
  midi_pac_send_data_1(data_2);
  midi_pac_send_data_1(data_3);
}