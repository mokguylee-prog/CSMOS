#include "smos/memory/multiboot.h"
#include "smos/compiler.h"
#include "smos/kernel.h"

#include <stddef.h>

#define MB2_TAG_MMAP 6U
#define MMAP_ENTRY_USABLE 1U

typedef struct {
    uint32_t total_size;
    uint32_t reserved;
} Mb2Header;

typedef struct {
    uint32_t type;
    uint32_t size;
} Mb2Tag;

typedef struct {
    uint32_t type;
    uint32_t size;
    uint32_t entry_size;
    uint32_t entry_version;
} Mb2MmapTag;

typedef struct PACKED {
    uint64_t base_addr;
    uint64_t length;
    uint32_t type;
    uint32_t reserved;
} Mb2MmapEntry;

static uint64_t max_u64(uint64_t a, uint64_t b) {
    return a > b ? a : b;
}

static void parse_mmap_tag(BumpAllocator *alloc, uintptr_t tag_addr) {
    const Mb2MmapTag *tag = (const Mb2MmapTag *)tag_addr;
    size_t entry_size = tag->entry_size;
    uintptr_t entries_start = tag_addr + sizeof(Mb2MmapTag);
    uintptr_t entries_end = tag_addr + tag->size;

    for (uintptr_t e = entries_start; e + entry_size <= entries_end; e += entry_size) {
        const Mb2MmapEntry *entry = (const Mb2MmapEntry *)e;
        if (entry->type == MMAP_ENTRY_USABLE) {
            uint64_t start = max_u64(entry->base_addr, 0x00200000ULL);
            uint64_t end = entry->base_addr + entry->length;
            if (start < end) {
                frame_allocator_add_region(alloc, start, end);
                kprint("  mmap: usable 0x%08llx..0x%08llx\n",
                       (unsigned long long)start,
                       (unsigned long long)end);
            }
        }
    }
}

void multiboot_feed_mmap(BumpAllocator *alloc, const uint8_t *mbi) {
    if (mbi == NULL) {
        return;
    }

    const Mb2Header *header = (const Mb2Header *)mbi;
    size_t offset = 8;

    while (offset < header->total_size) {
        const Mb2Tag *tag = (const Mb2Tag *)(mbi + offset);
        if (tag->type == 0) {
            break;
        }
        if (tag->type == MB2_TAG_MMAP) {
            parse_mmap_tag(alloc, (uintptr_t)(mbi + offset));
        }
        offset += (tag->size + 7U) & ~7U;
    }
}
