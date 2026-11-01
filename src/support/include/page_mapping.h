#ifndef __PAGE_MAPPING_H
#define __PAGE_MAPPING_H

typedef void (*support_page_mapping_callback_t)(void *context);

void page_mapping_init(void);
void page_mapping_deinit(void);

void page_mapping_run_on_p1(support_page_mapping_callback_t callback, void *context);
void page_mapping_run_on_p2(support_page_mapping_callback_t callback, void *context);

void page_mapping_activate_player_pages(void);
void page_mapping_activate_entry_list_page(void);
void page_mapping_reset_player_data_page(void);

void page_mapping_restore_application_pages(void);
void page_mapping_restore_application_page_2(void);


#endif /* __PAGE_MAPPING_H */