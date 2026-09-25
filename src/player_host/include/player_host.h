#pragma once

#include "player_interface.h"

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
void player_host_init(void);
void player_host_reset(void);

void player_host_load_player(const char* const song_name);
void player_host_load_song(const char* const song_name);

uint8_t player_host_total_segment_count(void);
uint8_t player_host_used_segment_count(void);
