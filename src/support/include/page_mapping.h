#ifndef __PAGE_MAPPING_H
#define __PAGE_MAPPING_H

#include "dos2_mapper.h"

typedef void (*support_page_mapping_callback_t)(void *context);

void page_mapping_set_default_page_1(dos2_mapper_handle_t page_1);
void page_mapping_set_default_page_2(dos2_mapper_handle_t page_2);
void page_mapping_run_on_p1(support_page_mapping_callback_t callback, void *context);
void page_mapping_restore_default_page_1(void);
void page_mapping_restore_default_page_2(void);

#endif /* __PAGE_MAPPING_H */