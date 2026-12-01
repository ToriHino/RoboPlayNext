#ifndef __MOONSOUND_SID_H
#define __MOONSOUND_SID_H

#include <stdint.h>

/*
 * SID_BACKEND_MOONSOUND: emulates the SID register file on the OPL4 FM section
 * (noise waveform uses the FM path too; no wave-ROM drums).
 *
 * Bind to the player interface when AUDIO_TYPE_SID (single or dual) is
 * requested and no real SID (PlaySoniq) is present:
 *
 *   g_player_interface->write_sid_register = moonsound_write_sid_register;
 *   g_player_interface->read_sid_register  = moonsound_read_sid_register;
 *   moonsound_sid_reset();
 */
void    moonsound_sid_reset(void);
void    moonsound_sid_silence(void);   /* mute; register/gate state is kept */
void    moonsound_sid_resume(void);    /* undo silence() (also automatic on the next
                                        * register write, see SID_SILENCE_AUTO_RESUME) */
void    moonsound_write_sid_register(const uint8_t reg, const uint8_t value);
uint8_t moonsound_read_sid_register(const uint8_t reg);

#endif /* __MOONSOUND_SID_H */