#ifndef __PAGE_MAPPING_H
#define __PAGE_MAPPING_H

void page_mapping_init(void);
void page_mapping_deinit(void);

void page_mapping_activate_application_page_1(void);
void page_mapping_activate_player_page_1(void);
void page_mapping_activate_player_pages(void);
void page_mapping_activate_entry_list_page(void);
void page_mapping_reset_player_data_page(void);

void page_mapping_restore_application_pages(void);
void page_mapping_restore_application_page_2(void);


#endif /* __PAGE_MAPPING_H */