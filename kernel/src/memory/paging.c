#include "smos/memory/paging.h"
#include "smos/io.h"
#include "smos/kernel.h"
#include "smos/memory/frame_allocator.h"
#include "smos/memory/heap.h"

#include <stdint.h>

#define PAGE_SIZE 0x1000ULL
#define PTE_PRESENT (1ULL << 0)
#define PTE_WRITABLE (1ULL << 1)
#define PTE_USER (1ULL << 2)
#define PTE_PWT (1ULL << 3)
#define PTE_PCD (1ULL << 4)
#define PTE_HUGE (1ULL << 7)
#define PTE_PAT (1ULL << 7)
#define PTE_GLOBAL (1ULL << 8)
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

static PageTable *alloc_table(void) {
    uint64_t frame = 0;
    BumpAllocator *alloc = frame_allocator_global();
    if (!frame_allocator_alloc(alloc, &frame)) {
        kpanic("OOM: no frame for page table");
    }
    PageTable *table = (PageTable *)(uintptr_t)frame;
    kmemset(table, 0, PAGE_SIZE);
    return table;
}

static PageTable *get_pml4(void) {
    return (PageTable *)(uintptr_t)(read_cr3() & 0x000FFFFFFFFFF000ULL);
}

static PageTable *next_table(PageTable *table, size_t index) {
    if (((*table)[index] & PTE_PRESENT) == 0) {
        PageTable *child = alloc_table();
        (*table)[index] = ((uint64_t)(uintptr_t)child) | PTE_PRESENT | PTE_WRITABLE;
        return child;
    }
    uint64_t entry = (*table)[index];
    if ((entry & PTE_HUGE) != 0) {
        return NULL;
    }
    return (PageTable *)(uintptr_t)(entry & 0x000FFFFFFFFFF000ULL);
}

static void map_page(PageTable *pml4, uintptr_t virt, uint64_t phys, uint64_t flags) {
    PageTable *pdpt = next_table(pml4, pml4_index(virt));
    PageTable *pd = next_table(pdpt, pdpt_index(virt));
    PageTable *pt = next_table(pd, pd_index(virt));
    (*pt)[pt_index(virt)] = (phys & 0x000FFFFFFFFFF000ULL) | flags;
    invlpg((void *)virt);
}

void paging_map(uint64_t virt, uint64_t phys) {
    map_page(get_pml4(), (uintptr_t)virt, phys,
             PTE_PRESENT | PTE_WRITABLE | PTE_NO_EXECUTE);
}

void paging_map_uc(uint64_t virt, uint64_t phys) {
    map_page(get_pml4(), (uintptr_t)virt, phys,
             PTE_PRESENT | PTE_WRITABLE | PTE_PWT | PTE_PCD | PTE_PAT | PTE_NO_EXECUTE);
}

void paging_map_heap(void) {
    PageTable *pml4 = get_pml4();
    BumpAllocator *alloc = frame_allocator_global();
    size_t page_count = (HEAP_SIZE + PAGE_SIZE - 1) / PAGE_SIZE;

    for (size_t i = 0; i < page_count; ++i) {
        uint64_t frame = 0;
        if (!frame_allocator_alloc(alloc, &frame)) {
            kpanic("OOM: no frame for heap");
        }
        map_page(pml4, HEAP_START + i * PAGE_SIZE, frame,
                 PTE_PRESENT | PTE_WRITABLE | PTE_NO_EXECUTE);
    }
}
