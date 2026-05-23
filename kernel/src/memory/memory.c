#include "smos/memory/memory.h"
#include "smos/kernel.h"
#include "smos/memory/frame_allocator.h"
#include "smos/memory/heap.h"
#include "smos/memory/multiboot.h"
#include "smos/memory/paging.h"
#include "smos/sync/mutex.h"

static KMutex frame_lock = KMUTEX_INITIALIZER;

void memory_init(const uint8_t *mbi) {
    BumpAllocator *alloc = frame_allocator_global();
    frame_allocator_init(alloc);

    KMutexGuard guard = kmutex_lock(&frame_lock);
    multiboot_feed_mmap(alloc, mbi);
    paging_map_heap(alloc);
    kmutex_unlock(&guard);

    heap_init();
    kprint("  heap: 1 MiB @ 0x%llx\n", (unsigned long long)HEAP_START);
}
