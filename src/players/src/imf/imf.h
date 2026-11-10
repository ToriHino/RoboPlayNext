/*
 * IMF: id Software Music Format player implementation for RoboPlay
 */

#ifndef __IMF_H
#define __IMF_H

#include <stdint.h>

/* =========================================================
 * Constants
 * ========================================================= */

typedef enum
{
  IMF_TYPE_0,
  IMF_TYPE_1
} IMF_TYPE;

/* =========================================================
 * Player Globals
 * ========================================================= */

float g_refresh;

static IMF_TYPE g_imf_type;
static uint16_t g_delay_counter;

/* =========================================================
 * Function declarations
 * ========================================================= */

void handle_imf_update(void);

#endif /* __IMF_H */