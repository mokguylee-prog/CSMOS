#include "smos/arch/x86_64/acpi.h"
#include "smos/compiler.h"
#include "smos/kernel.h"

#include <stddef.h>
#include <stdint.h>

#define MB2_TAG_ACPI_V1 14U
#define MB2_TAG_ACPI_V2 15U
#define MADT_SIG "APIC"

typedef struct PACKED {
    uint8_t signature[8];
    uint8_t checksum;
    uint8_t oem_id[6];
    uint8_t revision;
    uint32_t rsdt_address;
} Rsdp;

typedef struct PACKED {
    Rsdp v1;
    uint32_t length;
    uint64_t xsdt_address;
    uint8_t extended_checksum;
    uint8_t reserved[3];
} RsdpV2;

typedef struct PACKED {
    uint8_t signature[4];
    uint32_t length;
    uint8_t revision;
    uint8_t checksum;
    uint8_t oem_id[6];
    uint8_t oem_table_id[8];
    uint32_t oem_revision;
    uint32_t creator_id;
    uint32_t creator_revision;
} AcpiHeader;

typedef struct PACKED {
    AcpiHeader header;
    uint32_t local_apic_address;
    uint32_t flags;
} Madt;

typedef struct {
    uint32_t total_size;
    uint32_t reserved;
} Mb2Header;

typedef struct {
    uint32_t type;
    uint32_t size;
} Mb2Tag;

static bool validate_rsdp(const Rsdp *rsdp) {
    const uint8_t *bytes = (const uint8_t *)rsdp;
    uint8_t sum = 0;
    for (size_t i = 0; i < 20; ++i) {
        sum = (uint8_t)(sum + bytes[i]);
    }
    return sum == 0;
}

static const Rsdp *rsdp_from_mbi(const uint8_t *mbi) {
    const Mb2Header *header = (const Mb2Header *)mbi;
    size_t off = 8;

    while (off < header->total_size) {
        const Mb2Tag *tag = (const Mb2Tag *)(mbi + off);
        if (tag->type == 0) {
            break;
        }
        if (tag->type == MB2_TAG_ACPI_V1 || tag->type == MB2_TAG_ACPI_V2) {
            const Rsdp *rsdp = (const Rsdp *)(mbi + off + 8);
            if (validate_rsdp(rsdp)) {
                return rsdp;
            }
        }
        off += (tag->size + 7U) & ~7U;
    }

    return NULL;
}

static const Rsdp *rsdp_bios_scan(void) {
    for (uintptr_t addr = 0xE0000; addr <= 0xFFFFF; addr += 16) {
        const Rsdp *rsdp = (const Rsdp *)addr;
        if (kmemcmp(rsdp->signature, "RSD PTR ", 8) == 0 && validate_rsdp(rsdp)) {
            return rsdp;
        }
    }
    return NULL;
}

static const Rsdp *find_rsdp(const uint8_t *mbi) {
    if (mbi != NULL) {
        const Rsdp *rsdp = rsdp_from_mbi(mbi);
        if (rsdp != NULL) {
            return rsdp;
        }
    }
    return rsdp_bios_scan();
}

static const Madt *find_madt_in_sdt(uintptr_t sdt_addr, size_t ptr_size) {
    const AcpiHeader *header = (const AcpiHeader *)sdt_addr;
    uintptr_t entries_start = sdt_addr + sizeof(AcpiHeader);
    uintptr_t entries_end = sdt_addr + header->length;

    for (uintptr_t off = entries_start; off + ptr_size <= entries_end; off += ptr_size) {
        uintptr_t child_addr = ptr_size == 8
            ? (uintptr_t)(*(const uint64_t *)off)
            : (uintptr_t)(*(const uint32_t *)off);

        if (child_addr == 0) {
            continue;
        }

        const AcpiHeader *child = (const AcpiHeader *)child_addr;
        if (kmemcmp(child->signature, MADT_SIG, 4) == 0) {
            return (const Madt *)child_addr;
        }
    }

    return NULL;
}

static const Madt *find_madt(const Rsdp *rsdp) {
    if (rsdp->revision >= 2) {
        const RsdpV2 *v2 = (const RsdpV2 *)rsdp;
        if (v2->xsdt_address != 0) {
            const Madt *madt = find_madt_in_sdt((uintptr_t)v2->xsdt_address, 8);
            if (madt != NULL) {
                return madt;
            }
        }
    }

    if (rsdp->rsdt_address == 0) {
        return NULL;
    }
    return find_madt_in_sdt((uintptr_t)rsdp->rsdt_address, 4);
}

bool acpi_find_lapic_address(const uint8_t *mbi, uint64_t *out_addr) {
    const Rsdp *rsdp = find_rsdp(mbi);
    if (rsdp == NULL) {
        return false;
    }

    const Madt *madt = find_madt(rsdp);
    if (madt == NULL) {
        return false;
    }

    *out_addr = madt->local_apic_address;
    kprint("ACPI: LAPIC @ 0x%08x\n", madt->local_apic_address);
    return true;
}
