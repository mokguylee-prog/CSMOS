#include "smos/memory/heap.h"
#include "smos/kernel.h"

static uintptr_t heap_next = HEAP_START;
static uintptr_t heap_end = HEAP_START + HEAP_SIZE;

static uintptr_t align_up(uintptr_t value, size_t align) {
    uintptr_t mask = (uintptr_t)align - 1U;
    return (value + mask) & ~mask;
}

void heap_init(void) {
    heap_next = HEAP_START;
}

void *heap_alloc(size_t size, size_t align) {
    if (align == 0) {
        align = sizeof(void *);
    }

    uintptr_t ptr = align_up(heap_next, align);
    uintptr_t next = ptr + size;
    if (next < ptr || next > heap_end) {
        kpanic("allocation error: size=%llu align=%llu",
               (unsigned long long)size,
               (unsigned long long)align);
    }

    heap_next = next;
    return (void *)ptr;
}

void heap_free(void *ptr) {
    (void)ptr;
}
