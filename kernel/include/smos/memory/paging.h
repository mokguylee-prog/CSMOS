#ifndef SMOS_MEMORY_PAGING_H
#define SMOS_MEMORY_PAGING_H

#include <stdint.h>

void paging_map_heap(void);
void paging_map(uint64_t virt, uint64_t phys);
void paging_map_uc(uint64_t virt, uint64_t phys);

#endif
