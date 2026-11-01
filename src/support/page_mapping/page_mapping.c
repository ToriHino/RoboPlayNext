
/* 
 * Page mapping
 *
 * Provides support functions to run application functions on P1 and P2 while 
 * another segment is active.
 */

#include "dos2_mapper.h"
#include "dos2_functions.h"
#include "page_mapping.h"

static dos2_mapper_handle_t g_application_page_1;
static dos2_mapper_handle_t g_application_page_2;
static dos2_mapper_handle_t g_player_page;
static dos2_mapper_handle_t g_song_page;
static dos2_mapper_handle_t g_player_data_page;
static dos2_mapper_handle_t g_entry_list_page;

/* ------------------------------------------------------------------ */
/* page_mapping_init                                                  */
/*                                                                    */
/* Init page mapping support                                          */
/* ------------------------------------------------------------------ */
void page_mapping_init(void)
{
  // Initialize MSX-DOS2 mapper support
  if(!dos2_mapper_init()) dos2_terminate(_IBDOS); 

  // Store application application pages
  g_application_page_1 = dos2_mapper_get_p1();
  g_application_page_2 = dos2_mapper_get_p2();

  // Allocate dedicated pages used by the application
  g_player_page = dos2_mapper_alloc();
  g_song_page = dos2_mapper_alloc();
  g_player_data_page = g_song_page;
  g_entry_list_page = dos2_mapper_alloc();
}

/* ------------------------------------------------------------------ */
/* page_mapping_deinit                                                */
/*                                                                    */
/* Deinit page mapping support                                        */
/* ------------------------------------------------------------------ */
void page_mapping_deinit(void)
{
  // Restore original P1 and P2 memory segments
  page_mapping_restore_application_pages();

  // Shutdown MSX-DOS2 mapper support
  dos2_mapper_shutdown();
}

/* ------------------------------------------------------------------ */
/* page_mapping_run_on_p1                                             */
/*                                                                    */
/* Execute a callback function on application page 1                  */
/* ------------------------------------------------------------------ */
void page_mapping_run_on_p1(support_page_mapping_callback_t callback, void *context)
{
  dos2_mapper_handle_t backup_p1 = dos2_mapper_get_p1();
  dos2_mapper_put_p1(g_application_page_1);
  callback(context);
  dos2_mapper_put_p1(backup_p1);
}

/* ------------------------------------------------------------------ */
/* page_mapping_run_on_p2                                             */
/*                                                                    */
/* Execute a callback function on application page 2                  */
/* ------------------------------------------------------------------ */
void page_mapping_run_on_p2(support_page_mapping_callback_t callback, void *context)
{
  dos2_mapper_handle_t backup_p2 = dos2_mapper_get_p2();
  dos2_mapper_put_p2(g_application_page_2);
  callback(context);
  dos2_mapper_put_p2(backup_p2);
}

/* ------------------------------------------------------------------ */
/* page_mapping_activate_player_pages                                 */
/*                                                                    */
/* Activate the player and song segments on pages 1 and 2             */
/* ------------------------------------------------------------------ */
void page_mapping_activate_player_pages(void)
{
  dos2_mapper_put_p1(g_player_page);
  dos2_mapper_put_p2(g_player_data_page);
}

/* ------------------------------------------------------------------ */
/* page_mapping_activate_entry_list_page                              */
/*                                                                    */
/* Activate the entry-list segment on page 2                          */
/* ------------------------------------------------------------------ */
void page_mapping_activate_entry_list_page(void)
{
  dos2_mapper_put_p2(g_entry_list_page);
}

/* ------------------------------------------------------------------ */
/* page_mapping_reset_player_data_page                                */
/*                                                                    */
/* Reset the remembered player data segment to the initial song page  */
/* ------------------------------------------------------------------ */
void page_mapping_reset_player_data_page(void)
{
  g_player_data_page = g_song_page;
}

/* ------------------------------------------------------------------ */
/* page_mapping_restore_application_pages                             */
/*                                                                    */
/* Activate application segments on pages 1 and 2                     */
/* ------------------------------------------------------------------ */
void page_mapping_restore_application_pages(void)
{
  if(dos2_mapper_get_p1() == g_player_page)
    g_player_data_page = dos2_mapper_get_p2();

  dos2_mapper_put_p1(g_application_page_1);
  dos2_mapper_put_p2(g_application_page_2);
}

/* ------------------------------------------------------------------ */
/* page_mapping_restore_application_page_2                            */
/*                                                                    */
/* Activate the application segment on page 2                         */
/* ------------------------------------------------------------------ */
void page_mapping_restore_application_page_2(void)
{
  dos2_mapper_put_p2(g_application_page_2);
}