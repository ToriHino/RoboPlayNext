/*
 * Flat memory window
 *
 * The logical address space is divided into 16 KiB segments.
 * Physical segments may come from any DOS2 mapper slot.
 *
 * CPU window:
 *
 *     8000h-BFFFh  = currently selected logical segment
 *
 * The implementation is deliberately unchecked on reads after the
 * initial address validation. The caller must not read beyond the
 * allocated flat-memory object.
 *
 * For best performance, code and stack must NOT execute from or reside
 * in page 2 while flat-memory data is being accessed.
 */

/*
 * Configure the caller-provided physical-segment table.
 *
 * table_capacity is the maximum number of 16 KiB segments that may be
 * stored in the table.
 */

#ifndef __FLATMEM_H
#define __FLATMEM_H

#include <stdint.h>
#include "dos2_mapper.h"

/*
 * Initialize flatmem and setup the segment table.
 *
 * Return:
 *     0 = success
 *     1 = failure
 */
uint8_t flatmem_init(dos2_mapper_handle_t *table, uint16_t table_capacity);

/*
 * Allocate enough physical mapper segments for byte_size.
 *
 * The segment table supplied to flatmem_init() receives one
 * mapper_handle_t for every 16 KiB segment.
 *
 * Return:
 *     0 = success
 *     1 = failure
 *
 * A partially completed allocation is rolled back on failure.
 */
uint8_t flatmem_alloc(uint32_t byte_size) __sdcccall(1);

/*
 * Free all physical segments owned by the flat-memory object.
 */
void flatmem_free(void);

/*
 * Set the current logical address.
 *
 * Return:
 *     0 = valid address
 *     1 = outside allocated flat memory
 *
 * This maps the corresponding physical segment into page 2.
 */
uint8_t flatmem_set_address(uint32_t address) __sdcccall(1);

/*
 * Get the current logical address.
 */
uint32_t flatmem_get_address(void) __sdcccall(1);

/*
 * Sequential readers.
 *
 * read8 returns the next byte.
 * read16/read32 return little-endian values.
 *
 * Reads automatically cross 16 KiB boundaries and map the next
 * physical segment only when required.
 */
uint8_t flatmem_read8(void) __sdcccall(1);
uint16_t flatmem_read16(void) __sdcccall(1);
uint32_t flatmem_read32(void) __sdcccall(1);

/*
 * Copy size bytes from the current logical address into dst.
 *
 * The copy is optimized with LDIR and is split at 16 KiB boundaries.
 */
void flatmem_read(void *dst, uint16_t size) __sdcccall(1);

/*
 * Address of the currently mapped 16 KiB CPU window.
 *
 * This is always 8000h after successful flatmem_set_address(),
 * flatmem_alloc(), or a sequential boundary crossing.
 *
 * The returned pointer is only valid until the flat-memory mapping is
 * changed. It always refers to the current logical segment's page-2
 * window, starting at 8000h.
 */
#define FLATMEM_WINDOW ((uint8_t *)0x8000)

#endif /* __FLATMEM_H */
