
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
}

/* ------------------------------------------------------------------ */
/* page_mapping_deinit                                                */
/*                                                                    */
/* Deinit page mapping support                                        */
/* ------------------------------------------------------------------ */
void page_mapping_deinit(void)
{
  // Restore original P1 and P2 memory segments
  page_mapping_restore_application_page_1();
  page_mapping_restore_application_page_2();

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
  dos2_mapper_put_p1(g_application_page_2);
  callback(context);
  dos2_mapper_put_p1(backup_p2);
}

/* ------------------------------------------------------------------ */
/* page_mapping_restore_application_page_1                            */
/*                                                                    */
/* Activate application segment on page 1                             */
/* ------------------------------------------------------------------ */
void page_mapping_restore_application_page_1(void)
{
  dos2_mapper_put_p1(g_application_page_1);
}

/* ------------------------------------------------------------------ */
/* page_mapping_restore_application_page_2                            */
/*                                                                    */
/* Activate application segment on page 2                             */
/* ------------------------------------------------------------------ */
void page_mapping_restore_application_page_2(void)
{
  dos2_mapper_put_p2(g_application_page_2);
}