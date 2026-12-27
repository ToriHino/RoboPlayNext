/*
 * RoboPlay application - shared between roboplay_app.c and
 * roboplay_app_internal.c
 */

#ifndef __ROBOPLAY_APP_INTERNAL_H
#define __ROBOPLAY_APP_INTERNAL_H

/* Visualizer state for the song that is playing */
extern vis_group_t g_vis_layout[9];
extern uint8_t     g_vis_group_count;

void roboplay_app_draw_memory_info(void);
void roboplay_app_draw_song_description(void);

bool roboplay_app_start_playback(void);
bool roboplay_app_start_next_playback(void);
void roboplay_app_stop_playback(void);

#endif /* __ROBOPLAY_APP_INTERNAL_H */
