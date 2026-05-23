#include "smos/memory/frame_allocator.h"

#define FRAME_SIZE 0x1000ULL

static BumpAllocator global_frame_allocator;

static uint64_t align_up_4k(uint64_t value) {
    return (value + FRAME_SIZE - 1) & ~(FRAME_SIZE - 1);
}

static uint64_t align_down_4k(uint64_t value) {
    return value & ~(FRAME_SIZE - 1);
}

void frame_allocator_init(BumpAllocator *alloc) {
    alloc->count = 0;
    alloc->current = 0;
    for (size_t i = 0; i < FRAME_ALLOC_MAX_REGIONS; ++i) {
        alloc->regions[i].next = 0;
        alloc->regions[i].end = 0;
    }
}

void frame_allocator_add_region(BumpAllocator *alloc, uint64_t start, uint64_t end) {
    if (alloc->count >= FRAME_ALLOC_MAX_REGIONS) {
        return;
    }

    start = align_up_4k(start);
    end = align_down_4k(end);
    if (start < end) {
        alloc->regions[alloc->count].next = start;
        alloc->regions[alloc->count].end = end;
        alloc->count++;
    }
}

bool frame_allocator_alloc(BumpAllocator *alloc, uint64_t *out_frame) {
    while (alloc->current < alloc->count) {
        FrameRegion *region = &alloc->regions[alloc->current];
        if (region->next + FRAME_SIZE <= region->end) {
            *out_frame = region->next;
            region->next += FRAME_SIZE;
            return true;
        }
        alloc->current++;
    }

    return false;
}

BumpAllocator *frame_allocator_global(void) {
    return &global_frame_allocator;
}
