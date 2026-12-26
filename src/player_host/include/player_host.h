#ifndef __PLAYER_HOST_H
#define __PLAYER_HOST_H

#include <stdbool.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */

void player_host_init(void);
void player_host_reset(void);

bool player_host_load_player(const char *const song_name);
bool player_host_load_song(const char *const song_name);
void player_host_init_refresh_rate(void);

char   *player_host_get_player_info(void);
char   *player_host_get_song_title(void);
char   *player_host_get_song_author(void);
char   *player_host_get_song_description(void);
uint8_t player_host_get_subsongs(void);
void    player_host_rewind(const uint8_t subsong);
bool    player_host_update(void);

uint16_t player_host_total_segment_count(void);
uint16_t player_host_used_segment_count(void);

#endif /* __PLAYER_HOST_H */