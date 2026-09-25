
/* msx_devices.h - Header file for msx devices related functions
 *
 */

#ifndef __MSX_DEVICES_H
#define __MSX_DEVICES_H

#include "msx_devices_availability.h"

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
void msx_devices_probe_and_reset(MSX_DEVICES_AVAILABILITY * const availability);
void msx_devices_reset(MSX_DEVICES_AVAILABILITY * const availability);

#endif /* __MSX_DEVICES_H */
