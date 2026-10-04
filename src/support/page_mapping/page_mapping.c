#include "page_mapping.h"

static dos2_mapper_handle_t g_default_page_1;
static dos2_mapper_handle_t g_default_page_2;

/* ------------------------------------------------------------------ */
/* page_mapping_set_default_page_1                                         */
/*                                                                    */
/* Set the default page 1 segment to be used for the application.     */
/* ------------------------------------------------------------------ */
void page_mapping_set_default_page_1(dos2_mapper_handle_t page_1)
{
  g_default_page_1 = page_1;
}

/* ------------------------------------------------------------------ */
/* page_mapping_set_default_page_2                                         */
/*                                                                    */
/* Set the default page 2 segment to be used for the application.     */
/* ------------------------------------------------------------------ */
void page_mapping_set_default_page_2(dos2_mapper_handle_t page_2)
{
  g_default_page_2 = page_2;
}

/* ------------------------------------------------------------------ */
/* page_mapping_run_on_p1                                        */
/*                                                                    */
/* Execute a callback function with default page 1 segment active.    */
/* ------------------------------------------------------------------ */
void page_mapping_run_on_p1(support_page_mapping_callback_t callback, void *context)
{
  dos2_mapper_handle_t previous_p1 = dos2_mapper_get_p1();
  dos2_mapper_put_p1(g_default_page_1);
  callback(context);
  dos2_mapper_put_p1(previous_p1);
}

void page_mapping_restore_default_page_1(void)
{
  dos2_mapper_put_p1(g_default_page_1);
}

void page_mapping_restore_default_page_2(void)
{
  dos2_mapper_put_p2(g_default_page_2);
}