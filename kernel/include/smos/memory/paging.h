#ifndef SMOS_MEMORY_PAGING_H
#define SMOS_MEMORY_PAGING_H

#include "smos/memory/frame_allocator.h"

void paging_map_heap(BumpAllocator *alloc);

#endif
