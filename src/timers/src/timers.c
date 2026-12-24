#include "timers.h"

#include "opl.h"
#include "opm.h"
#include "moonsound/MoonSound.h"
#include "msx_audio/MSX-AUDIO.h"
#include "sfg/SFG-0x.h"
#include "makoto/Makoto.h"

#include "msx_devices_availability.h"
#include "player_host_audio_types.h"

static __sfr __at 0x99 vdp_status_register;

/* Select the appropriate timer backend based on available MSX devices. */
TIMER_BACKEND timers_select_backend(void)
{
  if (g_msx_devices_availability.moonsound_available) return TIMER_BACKEND_MOONSOUND;

  if (g_msx_devices_availability.msx_audio_available) return TIMER_BACKEND_MSX_AUDIO;

  if (g_msx_devices_availability.makoto_available) return TIMER_BACKEND_MAKOTO;

  if (g_msx_devices_availability.sfg_available) return TIMER_BACKEND_SFG;

  return TIMER_BACKEND_VDP; // final fallback (always present)
}

/* Configure timer to fire at the given refresh rate in Hz. */
void timers_set_refresh(uint16_t deci_hz)
{
  if (deci_hz == 0) return;

  switch (timers_select_backend())
  {
  case TIMER_BACKEND_MOONSOUND:
    moonsound_set_timer(deci_hz);
    break;
  case TIMER_BACKEND_MSX_AUDIO:
    msx_audio_set_timer(deci_hz);
    break;
  case TIMER_BACKEND_MAKOTO:
    makoto_set_timer(deci_hz);
    break;
  case TIMER_BACKEND_SFG:
    sfg_set_timer(deci_hz);
    break;
  case TIMER_BACKEND_VDP:
    // nothing to program; rate is fixed by the VDP
    break;
  default:
    break;
  }
}

// Start the hardware timers to begin generating refresh ticks. */
void timers_start(void)
{
  /* Disable interrupts to ensure polling-only operation. */
  __asm di __endasm;
}

/* Check if the next timer tick has occurred. */
bool timers_next_tick_occurred(void)
{
  switch (timers_select_backend())
  {
  case TIMER_BACKEND_MOONSOUND:
    return (moonsound_read_status_register() & (OPL_TIMER1_MASK | OPL_TIMER2_MASK)) != 0;
  case TIMER_BACKEND_MSX_AUDIO:
    return (msx_audio_read_status_register() & (OPL_TIMER1_MASK | OPL_TIMER2_MASK)) != 0;
  case TIMER_BACKEND_MAKOTO:
    return (makoto_read_status_register_0() & (MAKOTO_STATUS_TIMER_A | MAKOTO_STATUS_TIMER_B)) != 0;
  case TIMER_BACKEND_SFG:
    return (sfg_read_status_register() & OPM_STATUS_MASK) != 0;
  case TIMER_BACKEND_VDP:
    // bit 7 of the status register is the frame-interrupt flag
    return (vdp_status_register & 0x80) != 0;
  default:
    return false;
  }
}

/* Reset any hardware timer that is running. */
void timers_reset(void)
{
  switch (timers_select_backend())
  {
  case TIMER_BACKEND_MOONSOUND:
    moonsound_reset_timer_flag();
    break;
  case TIMER_BACKEND_MSX_AUDIO:
    msx_audio_reset_timer_flag();
    break;
  case TIMER_BACKEND_MAKOTO:
    makoto_reset_timer_flag();
    break;
  case TIMER_BACKEND_SFG:
    sfg_reset_timer_flag();
    break;
  case TIMER_BACKEND_VDP:
    // reading the status register clears the flag
    vdp_status_register;
    break;
  default:
    break;
  }
}

/* Stop hardware timers. */
void timers_stop(void)
{
  switch (timers_select_backend())
  {
  case TIMER_BACKEND_MOONSOUND:
    moonsound_stop_timer();
    break;
  case TIMER_BACKEND_MSX_AUDIO:
    msx_audio_stop_timer();
    break;
  case TIMER_BACKEND_MAKOTO:
    makoto_stop_timer();
    break;
  case TIMER_BACKEND_SFG:
    sfg_stop_timer();
    break;
  default:
    break;
  }

  timers_reset();

  /* Re-enable interrupts after stopping the timers. */
  __asm ei __endasm;
}