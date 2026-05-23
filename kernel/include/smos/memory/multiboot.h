#ifndef SMOS_MEMORY_MULTIBOOT_H
#define SMOS_MEMORY_MULTIBOOT_H

#include <stdint.h>
#include "smos/memory/frame_allocator.h"

void multiboot_feed_mmap(BumpAllocator *alloc, const uint8_t *mbi);

#endif
