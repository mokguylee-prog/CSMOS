#include <stddef.h>
#include <stdint.h>

#define KERNEL_BUFFER ((const uint8_t *)0x20000)
#define MBI_ADDRESS ((uint8_t *)0x70000)
#define MULTIBOOT2_BOOTLOADER_MAGIC 0x36d76289U

#define PT_LOAD 1U
#define ELF_MAGIC 0x464c457fU

typedef struct {
    uint8_t ident[16];
    uint16_t type;
    uint16_t machine;
    uint32_t version;
    uint64_t entry;
    uint64_t phoff;
    uint64_t shoff;
    uint32_t flags;
    uint16_t ehsize;
    uint16_t phentsize;
    uint16_t phnum;
    uint16_t shentsize;
    uint16_t shnum;
    uint16_t shstrndx;
} Elf64_Ehdr;

typedef struct {
    uint32_t type;
    uint32_t flags;
    uint64_t offset;
    uint64_t vaddr;
    uint64_t paddr;
    uint64_t filesz;
    uint64_t memsz;
    uint64_t align;
} Elf64_Phdr;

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

typedef struct __attribute__((packed)) {
    uint64_t base_addr;
    uint64_t length;
    uint32_t type;
    uint32_t reserved;
} Mb2MmapEntry;

static volatile uint16_t *const vga = (volatile uint16_t *)0xb8000;
static size_t cursor;

static void putc(char ch) {
    if (ch == '\n') {
        cursor = (cursor / 80U + 1U) * 80U;
        return;
    }
    vga[cursor++ % (80U * 25U)] = (uint16_t)ch | 0x0f00U;
}

static void puts(const char *s) {
    while (*s != '\0') {
        putc(*s++);
    }
}

static void halt(const char *message) {
    puts(message);
    for (;;) {
        __asm__ volatile("hlt");
    }
}

static void *memcpy32(void *dst, const void *src, size_t len) {
    uint8_t *d = dst;
    const uint8_t *s = src;
    while (len-- != 0) {
        *d++ = *s++;
    }
    return dst;
}

static void *memset32(void *dst, int value, size_t len) {
    uint8_t *d = dst;
    while (len-- != 0) {
        *d++ = (uint8_t)value;
    }
    return dst;
}

static void build_minimal_mbi(void) {
    Mb2Header *header = (Mb2Header *)MBI_ADDRESS;
    Mb2MmapTag *mmap = (Mb2MmapTag *)(MBI_ADDRESS + sizeof(Mb2Header));
    Mb2MmapEntry *entry = (Mb2MmapEntry *)((uint8_t *)mmap + sizeof(Mb2MmapTag));
    Mb2Tag *end = (Mb2Tag *)((uint8_t *)entry + sizeof(Mb2MmapEntry));

    header->total_size = sizeof(Mb2Header)
        + sizeof(Mb2MmapTag)
        + sizeof(Mb2MmapEntry)
        + sizeof(Mb2Tag);
    header->reserved = 0;

    mmap->type = 6;
    mmap->size = sizeof(Mb2MmapTag) + sizeof(Mb2MmapEntry);
    mmap->entry_size = sizeof(Mb2MmapEntry);
    mmap->entry_version = 0;

    entry->base_addr = 0;
    entry->length = 128ULL * 1024ULL * 1024ULL;
    entry->type = 1;
    entry->reserved = 0;

    end->type = 0;
    end->size = 8;
}

static uint32_t load_kernel_elf(void) {
    const Elf64_Ehdr *ehdr = (const Elf64_Ehdr *)KERNEL_BUFFER;
    const uint32_t *magic = (const uint32_t *)ehdr->ident;

    if (*magic != ELF_MAGIC || ehdr->ident[4] != 2 || ehdr->machine != 0x3e) {
        halt("Invalid x86-64 ELF kernel\n");
    }

    const Elf64_Phdr *phdrs = (const Elf64_Phdr *)(KERNEL_BUFFER + ehdr->phoff);
    for (uint16_t i = 0; i < ehdr->phnum; ++i) {
        const Elf64_Phdr *ph = &phdrs[i];
        if (ph->type != PT_LOAD) {
            continue;
        }

        void *dst = (void *)(uintptr_t)ph->paddr;
        const void *src = KERNEL_BUFFER + ph->offset;
        memcpy32(dst, src, (size_t)ph->filesz);
        if (ph->memsz > ph->filesz) {
            memset32((uint8_t *)dst + ph->filesz, 0, (size_t)(ph->memsz - ph->filesz));
        }
    }

    return (uint32_t)ehdr->entry;
}

static void jump_to_kernel(uint32_t entry) {
    build_minimal_mbi();
    __asm__ volatile(
        "movl %0, %%eax\n"
        "movl %1, %%ebx\n"
        "jmp *%2\n"
        :
        : "i"(MULTIBOOT2_BOOTLOADER_MAGIC), "r"((uint32_t)(uintptr_t)MBI_ADDRESS), "r"(entry)
        : "eax", "ebx", "memory");
    __builtin_unreachable();
}

void bootloader_main(void) {
    puts("CSMOS BIOS bootloader\n");
    uint32_t entry = load_kernel_elf();
    puts("Kernel ELF loaded\n");
    jump_to_kernel(entry);
}
