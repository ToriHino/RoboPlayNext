#ifndef __PLAYER_HOST_FILE_H
#define __PLAYER_HOST_FILE_H

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
void player_host_file_bind_player_interface(void);

bool player_host_file_exists(const char *const file_name);

bool     player_host_file_is_open(void);
uint32_t player_host_file_get_size(void);
uint32_t player_host_file_get_position(void);
uint16_t player_host_file_read(void *const destination, const uint16_t length);

#endif /* __PLAYER_HOST_FILE_H */