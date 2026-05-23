#ifndef SMOS_MEMORY_FRAME_ALLOCATOR_H
#define SMOS_MEMORY_FRAME_ALLOCATOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FRAME_ALLOC_MAX_REGIONS 16

typedef struct {
    uint64_t next;
    uint64_t end;
} FrameRegion;

typedef struct {
    FrameRegion regions[FRAME_ALLOC_MAX_REGIONS];
    size_t count;
    size_t current;
} BumpAllocator;

void frame_allocator_init(BumpAllocator *alloc);
void frame_allocator_add_region(BumpAllocator *alloc, uint64_t start, uint64_t end);
bool frame_allocator_alloc(BumpAllocator *alloc, uint64_t *out_frame);
BumpAllocator *frame_allocator_global(void);

#endif
