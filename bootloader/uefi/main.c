#include <stddef.h>
#include "efi.h"

#define CSMOS_KERNEL_PATH L"\\EFI\\CSMOS\\csmos.elf"

static void uefi_print(EFI_SYSTEM_TABLE *st, const char *msg) {
    CHAR16 buf[256];
    UINTN i;
    for (i = 0; msg[i] && i < 255; i++)
        buf[i] = (CHAR16)msg[i];
    buf[i] = 0;
    st->ConOut->OutputString(st->ConOut, buf);
}

#define ELF_MAGIC   0x464C457FU
#define PT_LOAD     1
#define SHT_SYMTAB  2
#define SHT_STRTAB  3
#define MB2_MAGIC   0x36D76289U

typedef struct {
    uint8_t  e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} Elf64_Ehdr;

typedef struct {
    uint32_t p_type;
    uint32_t p_flags;
    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
} Elf64_Phdr;

typedef struct {
    uint32_t sh_name;
    uint32_t sh_type;
    uint64_t sh_flags;
    uint64_t sh_addr;
    uint64_t sh_offset;
    uint64_t sh_size;
    uint32_t sh_link;
    uint32_t sh_info;
    uint64_t sh_addralign;
    uint64_t sh_entsize;
} Elf64_Shdr;

typedef struct {
    uint32_t st_name;
    uint8_t  st_info;
    uint8_t  st_other;
    uint16_t st_shndx;
    uint64_t st_value;
    uint64_t st_size;
} Elf64_Sym;

typedef struct { uint32_t total_size; uint32_t reserved; } Mb2Header;
typedef struct { uint32_t type; uint32_t size; } Mb2Tag;
typedef struct { uint32_t type; uint32_t size; uint32_t entry_size; uint32_t entry_version; } Mb2MmapTag;
typedef struct __attribute__((packed)) { uint64_t base; uint64_t len; uint32_t type; uint32_t rsvd; } Mb2MmapEntry;
typedef struct __attribute__((packed)) { uint32_t type; uint32_t size; uint64_t addr; uint32_t pitch; uint32_t w; uint32_t h; uint8_t bpp; uint8_t fb_type; uint16_t rsvd; uint8_t rp; uint8_t rs; uint8_t gp; uint8_t gs; uint8_t bp; uint8_t bs; } Mb2FbTag;
typedef struct { uint32_t type; uint32_t size; } Mb2EndTag;

#define MB2_TAG_MMAP        6
#define MB2_TAG_FRAMEBUFFER 8
#define MB2_TAG_ACPI_V2     15
#define MB2_TAG_END         0

static UINT64 find_symbol(Elf64_Ehdr *ehdr, const char *name, void *buf) {
    Elf64_Shdr *shdr = (Elf64_Shdr *)((uint8_t *)buf + ehdr->e_shoff);
    char *shstr = (char *)((uint8_t *)buf + shdr[ehdr->e_shstrndx].sh_offset);
    int symtab = -1, strtab = -1;
    for (int i = 0; i < ehdr->e_shnum; i++) {
        if (shdr[i].sh_type == SHT_SYMTAB) symtab = i;
        if (shdr[i].sh_type == SHT_STRTAB && i != ehdr->e_shstrndx) strtab = i;
    }
    if (symtab < 0) return 0;
    Elf64_Sym *sym = (Elf64_Sym *)((uint8_t *)buf + shdr[symtab].sh_offset);
    int n = (int)(shdr[symtab].sh_size / sizeof(Elf64_Sym));
    char *str = (char *)((uint8_t *)buf + (strtab >= 0 ? shdr[strtab].sh_offset : 0));
    if (!str) str = shstr;
    for (int i = 0; i < n; i++) {
        const char *sn = str + sym[i].st_name;
        int match = 1;
        for (int j = 0;; j++) {
            if (name[j] != sn[j]) { match = 0; break; }
            if (name[j] == 0) break;
        }
        if (match && sym[i].st_value)
            return sym[i].st_value;
    }
    return 0;
}

EFI_STATUS efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable) {
    EFI_BOOT_SERVICES *bs = SystemTable->BootServices;
    EFI_LOADED_IMAGE_PROTOCOL *loaded = NULL;
    EFI_GUID loaded_guid = EFI_LOADED_IMAGE_PROTOCOL_GUID;
    EFI_FILE_PROTOCOL *root = NULL, *kf = NULL;
    EFI_PHYSICAL_ADDRESS file_pa = 0, mbi_pa = 0;
    void *file_buf = NULL;
    UINTN map_key = 0, desc_size = 0;
    UINT32 desc_ver = 0;
    EFI_STATUS status;

    uefi_print(SystemTable, "CSMOS UEFI bootloader\r\n");

    /* ---- 1. LoadedImage protocol ---- */
    status = bs->HandleProtocol(ImageHandle, &loaded_guid, (void **)&loaded);
    if (status != EFI_SUCCESS) { uefi_print(SystemTable, "ERR: LoadedImage\r\n"); goto fail; }

    /* ---- 2. Open root directory on boot device ---- */
    {
        EFI_GUID fs_guid = EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID;
        EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs = NULL;
        status = bs->HandleProtocol(loaded->DeviceHandle, &fs_guid, (void **)&fs);
        if (status != EFI_SUCCESS) { uefi_print(SystemTable, "ERR: FileSystem\r\n"); goto fail; }
        status = fs->OpenVolume(fs, (void **)&root);
        if (status != EFI_SUCCESS) { uefi_print(SystemTable, "ERR: OpenVolume\r\n"); goto fail; }
    }

    /* ---- 3. Open kernel ELF ---- */
    status = root->Open(root, (void **)&kf, CSMOS_KERNEL_PATH, 1, 0);
    if (status != EFI_SUCCESS) { uefi_print(SystemTable, "ERR: csmos.elf not found\r\n"); goto fail; }

    /* ---- 4. Read entire kernel file ---- */
    {
        UINT64 fsize = 0;
        kf->SetPosition(kf, 0xFFFFFFFFFFFFFFFFULL);
        kf->GetPosition(kf, &fsize);
        kf->SetPosition(kf, 0);
        if (fsize < sizeof(Elf64_Ehdr)) { uefi_print(SystemTable, "ERR: file too small\r\n"); goto fail; }
        UINTN np = EFI_SIZE_TO_PAGES((UINTN)fsize);
        status = bs->AllocatePages(0, EfiLoaderData, np, &file_pa);
        if (status != EFI_SUCCESS) { uefi_print(SystemTable, "ERR: file buf\r\n"); goto fail; }
        file_buf = (void *)(UINTN)file_pa;
        UINTN rs = (UINTN)fsize;
        status = kf->Read(kf, &rs, file_buf);
        if (status != EFI_SUCCESS) { uefi_print(SystemTable, "ERR: read\r\n"); goto fail; }
        kf->Close(kf); kf = NULL;
    }

    Elf64_Ehdr *ehdr = (Elf64_Ehdr *)file_buf;
    if (*(uint32_t *)ehdr->e_ident != ELF_MAGIC || ehdr->e_phentsize != sizeof(Elf64_Phdr)) {
        uefi_print(SystemTable, "ERR: bad ELF magic\r\n"); goto fail;
    }

    /* ---- 5. Load PT_LOAD segments at p_paddr ---- */
    uefi_print(SystemTable, "Loading ELF segments...\r\n");
    for (uint16_t i = 0; i < ehdr->e_phnum; i++) {
        Elf64_Phdr *ph = (Elf64_Phdr *)((uint8_t *)file_buf
                         + ehdr->e_phoff + i * ehdr->e_phentsize);
        if (ph->p_type != PT_LOAD) continue;
        UINTN sp = EFI_SIZE_TO_PAGES(ph->p_memsz);
        EFI_PHYSICAL_ADDRESS pa = (EFI_PHYSICAL_ADDRESS)ph->p_paddr;
        status = bs->AllocatePages(1, EfiLoaderData, sp, &pa);
        if (status != EFI_SUCCESS) { uefi_print(SystemTable, "ERR: seg alloc\r\n"); goto fail; }
        uint8_t *dst = (uint8_t *)(UINTN)pa;
        uint8_t *src = (uint8_t *)file_buf + ph->p_offset;
        UINTN cs = ph->p_filesz < ph->p_memsz ? (UINTN)ph->p_filesz : (UINTN)ph->p_memsz;
        for (UINTN j = 0; j < cs; j++) dst[j] = src[j];
        for (UINTN j = cs; j < ph->p_memsz; j++) dst[j] = 0;
    }

    /* ---- 6. Find _start_uefi symbol ---- */
    UINT64 entry_point = find_symbol(ehdr, "_start_uefi", file_buf);
    if (!entry_point) { uefi_print(SystemTable, "ERR: _start_uefi not found\r\n"); goto fail; }

    /* ---- 7. Build Multiboot2 info ---- */
    {
        /* Get initial memory map size */
        UINTN mmap_size = 0;
        bs->GetMemoryMap(&mmap_size, NULL, &map_key, &desc_size, &desc_ver);

        /* Allocate generously for MBI */
        UINTN mbi_sz = sizeof(Mb2Header) + sizeof(Mb2MmapTag)
                     + mmap_size + sizeof(Mb2FbTag) + 128
                     + sizeof(Mb2EndTag) + 256;
        UINTN mbi_np = EFI_SIZE_TO_PAGES(mbi_sz);
        mbi_pa = 0xFFFFFFFF;
        status = bs->AllocatePages(1, EfiLoaderData, mbi_np, &mbi_pa);
        if (status != EFI_SUCCESS) { uefi_print(SystemTable, "ERR: MBI alloc\r\n"); goto fail; }

        uint8_t *mbi = (uint8_t *)(UINTN)mbi_pa;
        uint8_t *p = mbi + sizeof(Mb2Header);

        /* Re-query size after MBI allocation */
        mmap_size = 0;
        bs->GetMemoryMap(&mmap_size, NULL, &map_key, &desc_size, &desc_ver);

        /* Memory map tag */
        {
            uint8_t *efi_buf = p + sizeof(Mb2MmapTag);
            UINTN efi_bytes = mmap_size + 256;
            bs->GetMemoryMap(&efi_bytes, (void *)efi_buf, &map_key, &desc_size, &desc_ver);

            Mb2MmapTag *mt = (Mb2MmapTag *)p;
            mt->type = MB2_TAG_MMAP;
            mt->size = (uint32_t)(sizeof(Mb2MmapTag) + efi_bytes);
            mt->entry_size = (uint32_t)sizeof(Mb2MmapEntry);
            mt->entry_version = 0;

            uint8_t *out = p + sizeof(Mb2MmapTag);
            UINTN ne = efi_bytes / desc_size;
            for (UINTN ei = 0; ei < ne; ei++) {
                EFI_MEMORY_DESCRIPTOR *ed = (EFI_MEMORY_DESCRIPTOR *)(efi_buf + ei * desc_size);
                Mb2MmapEntry *me = (Mb2MmapEntry *)out;
                me->base = ed->PhysicalStart;
                me->len = EFI_PAGES_TO_SIZE(ed->NumberOfPages);
                switch (ed->Type) {
                case EfiConventionalMemory:
                case EfiBootServicesCode:
                case EfiBootServicesData:
                    me->type = 1; break;
                case EfiACPIReclaimMemory:  me->type = 3; break;
                case EfiACPIMemoryNVS:      me->type = 4; break;
                default:                    me->type = 2; break;
                }
                out += sizeof(Mb2MmapEntry);
            }
            p = out;
        }

        /* ACPI RSDP tag */
        {
            EFI_GUID ag = ACPI_TABLE_GUID;
            for (UINTN ti = 0; ti < SystemTable->NumberOfTableEntries; ti++) {
                EFI_CONFIGURATION_TABLE *ct = &SystemTable->ConfigurationTable[ti];
                UINT32 *g = (UINT32 *)&ct->VendorGuid;
                UINT32 *a = (UINT32 *)&ag;
                int match = 1;
                for (int gi = 0; gi < 4; gi++)
                    if (g[gi] != a[gi]) { match = 0; break; }
                if (match) {
                    uint8_t *r = (uint8_t *)ct->VendorTable;
                    uint32_t ts = (uint32_t)(sizeof(Mb2Tag) + 36);
                    Mb2Tag *t = (Mb2Tag *)p;
                    t->type = MB2_TAG_ACPI_V2; t->size = ts;
                    for (int bi = 0; bi < 36; bi++) p[sizeof(Mb2Tag) + bi] = r[bi];
                    p += ts;
                    break;
                }
            }
        }

        /* End tag */
        {
            Mb2EndTag *et = (Mb2EndTag *)p;
            et->type = MB2_TAG_END; et->size = 8; p += 8;
        }
        while ((UINTN)(p - mbi) & 7) *p++ = 0;
        ((Mb2Header *)mbi)->total_size = (uint32_t)(p - mbi);
        ((Mb2Header *)mbi)->reserved = 0;
    }

    /* ---- 8. Exit boot services ---- */
    {
        EFI_MEMORY_DESCRIPTOR *fm = NULL;
        UINTN fs = 0;
        bs->GetMemoryMap(&fs, NULL, &map_key, &desc_size, &desc_ver);
        UINTN fp = EFI_SIZE_TO_PAGES(fs + 256);
        EFI_PHYSICAL_ADDRESS fa = 0;
        bs->AllocatePages(0, EfiLoaderData, fp, &fa);
        fm = (EFI_MEMORY_DESCRIPTOR *)(UINTN)fa;
        bs->GetMemoryMap(&fs, fm, &map_key, &desc_size, &desc_ver);
        status = bs->ExitBootServices(ImageHandle, map_key);
        if (status != EFI_SUCCESS) {
            bs->GetMemoryMap(&fs, fm, &map_key, &desc_size, &desc_ver);
            status = bs->ExitBootServices(ImageHandle, map_key);
        }
    }

    /* ---- 9. Jump to kernel _start_uefi ---- */
    {
        void (*entry)(void *mbi) = (void (*)(void *))(UINTN)entry_point;
        __asm__ volatile("cli");
        entry((void *)(UINTN)mbi_pa);
    }

    return EFI_SUCCESS;

fail:
    uefi_print(SystemTable, "CSMOS boot FAILED\r\n");
    while (1) __asm__("hlt");
    return EFI_LOAD_ERROR;
}
