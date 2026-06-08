#include "smos/memory/dma.h"
#include "smos/io.h"
#include "smos/kernel.h"
#include "smos/memory/frame_allocator.h"
#include "smos/memory/paging.h"

#define DMA_REGION_BASE  0x500000000000ULL
#define DMA_REGION_SIZE  (64ULL * 1024 * 1024)
#define PAGE_SIZE        0x1000ULL

static uint64_t dma_next = DMA_REGION_BASE;

void *dma_alloc_contiguous(size_t size, uint64_t *out_phys) {
    size = (size + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
    size_t pages = size / PAGE_SIZE;

    uint64_t first_frame = 0;
    BumpAllocator *alloc = frame_allocator_global();

    if (!frame_allocator_alloc(alloc, &first_frame)) {
        return NULL;
    }

    if (out_phys != NULL) {
        *out_phys = first_frame;
    }

    uint64_t virt = dma_next;
    dma_next += size;

    uint64_t phys = first_frame;
    for (size_t i = 0; i < pages; ++i) {
        uint64_t frame = phys + i * PAGE_SIZE;
        paging_map(virt + i * PAGE_SIZE, frame);
    }

    return (void *)(uintptr_t)virt;
}

void dma_free_contiguous(void *virt, size_t size) {
    (void)virt;
    (void)size;
}

void *mmio_map_uncached(uint64_t phys_addr, size_t size) {
    size = (size + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

    uint64_t virt = dma_next;
    dma_next += size;

    uint64_t aligned_phys = phys_addr & ~(PAGE_SIZE - 1);
    size_t pages = size / PAGE_SIZE;

    for (size_t i = 0; i < pages; ++i) {
        paging_map_uc(virt + i * PAGE_SIZE, aligned_phys + i * PAGE_SIZE);
    }

    return (void *)(uintptr_t)(virt + (phys_addr - aligned_phys));
}
