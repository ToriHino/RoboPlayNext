#include "timers.h"

#include "opl.h"
#include "msx_audio/MSX-AUDIO.h"
#include "moonsound/MoonSound.h"

#include "msx_devices_availability.h"
#include "player_host_audio_types.h"

/* Select the appropriate timer backend based on available MSX devices. */
static TIMER_BACKEND timers_select_backend(void)
{
  if (g_msx_devices_availability.moonsound_available)
  {
    return TIMER_BACKEND_MOONSOUND;
  }

  if (g_msx_devices_availability.msx_audio_available)
  {
    return TIMER_BACKEND_MSX_AUDIO;
  }

  return TIMER_BACKEND_NONE;
}

/* Read the underlying OPL status register (backend-specific). */
static uint8_t timers_read_status(void)
{
  switch (timers_select_backend())
  {
    case TIMER_BACKEND_MSX_AUDIO:
      return msx_audio_read_status();
    case TIMER_BACKEND_MOONSOUND:
      return moonsound_read_status_register();
    default:
      return 0x00;
  }
}

/* Configure timer to fire at the given refresh rate in Hz. */
void timers_set_refresh(float refresh_rate)
{
  if (refresh_rate <= 0.0f || refresh_rate != refresh_rate)
    return;

  switch (timers_select_backend())
  {
    case TIMER_BACKEND_MSX_AUDIO:
      msx_audio_set_timer(refresh_rate);
      break;
    case TIMER_BACKEND_MOONSOUND:
      moonsound_set_timer(refresh_rate);
      break;
    default:
      break;
  }
}

// Start the hardware timers to begin generating refresh ticks. */
void timers_start(void)
{
  /* Disable interrupts to ensure polling-only operation. */
__asm
  di
__endasm;
}

/* Check if the next timer tick has occurred. */
bool timers_next_tick_occurred(void)
{
  switch (timers_select_backend())
  {
    case TIMER_BACKEND_MSX_AUDIO:
      return (msx_audio_read_status() & (OPL_TIMER1_MASK | OPL_TIMER2_MASK)) != 0;
    case TIMER_BACKEND_MOONSOUND:
      return (moonsound_read_status_register() & (OPL_TIMER1_MASK | OPL_TIMER2_MASK)) != 0;
    default:
      return false;
  }
}

/* Reset any hardware timer that is running. */
  void timers_reset(void)
{
  switch (timers_select_backend())
  {
    case TIMER_BACKEND_MSX_AUDIO:
      msx_audio_reset_timer_flag();
      break;
    case TIMER_BACKEND_MOONSOUND:
      moonsound_reset_timer_flag();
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
    case TIMER_BACKEND_MSX_AUDIO:
      msx_audio_stop_timer();
      break;
    case TIMER_BACKEND_MOONSOUND:
      moonsound_stop_timer();
      break;
    default:
      break;
  }

  timers_reset();

  /* Re-enable interrupts after stopping the timers. */
  __asm
  ei
  __endasm;

}
