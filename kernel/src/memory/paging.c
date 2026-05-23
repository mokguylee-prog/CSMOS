#include "smos/memory/paging.h"
#include "smos/io.h"
#include "smos/kernel.h"
#include "smos/memory/heap.h"

#include <stdint.h>

#define PAGE_SIZE 0x1000ULL
#define PTE_PRESENT (1ULL << 0)
#define PTE_WRITABLE (1ULL << 1)
#define PTE_NO_EXECUTE (1ULL << 63)

typedef uint64_t PageTable[512];

static size_t pml4_index(uintptr_t addr) {
    return (addr >> 39) & 0x1FFU;
}

static size_t pdpt_index(uintptr_t addr) {
    return (addr >> 30) & 0x1FFU;
}

static size_t pd_index(uintptr_t addr) {
    return (addr >> 21) & 0x1FFU;
}

static size_t pt_index(uintptr_t addr) {
    return (addr >> 12) & 0x1FFU;
}

static PageTable *alloc_table(BumpAllocator *alloc) {
    uint64_t frame = 0;
    if (!frame_allocator_alloc(alloc, &frame)) {
        kpanic("OOM: no frame for page table");
    }

    PageTable *table = (PageTable *)(uintptr_t)frame;
    kmemset(table, 0, PAGE_SIZE);
    return table;
}

static PageTable *next_table(PageTable *table, size_t index, BumpAllocator *alloc) {
    if (((*table)[index] & PTE_PRESENT) == 0) {
        PageTable *child = alloc_table(alloc);
        (*table)[index] = ((uint64_t)(uintptr_t)child) | PTE_PRESENT | PTE_WRITABLE;
        return child;
    }

    return (PageTable *)(uintptr_t)((*table)[index] & 0x000FFFFFFFFFF000ULL);
}

static void map_page(PageTable *pml4, uintptr_t virt, uint64_t phys, BumpAllocator *alloc) {
    PageTable *pdpt = next_table(pml4, pml4_index(virt), alloc);
    PageTable *pd = next_table(pdpt, pdpt_index(virt), alloc);
    PageTable *pt = next_table(pd, pd_index(virt), alloc);

    (*pt)[pt_index(virt)] = (phys & 0x000FFFFFFFFFF000ULL)
        | PTE_PRESENT
        | PTE_WRITABLE
        | PTE_NO_EXECUTE;
    invlpg((void *)virt);
}

void paging_map_heap(BumpAllocator *alloc) {
    PageTable *pml4 = (PageTable *)(uintptr_t)(read_cr3() & 0x000FFFFFFFFFF000ULL);
    size_t page_count = (HEAP_SIZE + PAGE_SIZE - 1) / PAGE_SIZE;

    for (size_t i = 0; i < page_count; ++i) {
        uint64_t frame = 0;
        if (!frame_allocator_alloc(alloc, &frame)) {
            kpanic("OOM: no frame for heap");
        }
        map_page(pml4, HEAP_START + i * PAGE_SIZE, frame, alloc);
    }
}
