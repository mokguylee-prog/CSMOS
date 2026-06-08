#ifndef SMOS_ARCH_X86_64_ACPI_H
#define SMOS_ARCH_X86_64_ACPI_H

#include <stdbool.h>
#include <stdint.h>
#include "smos/compiler.h"

#define MADT_ENTRY_IOAPIC 1
#define MADT_ENTRY_ISO    2

typedef struct PACKED {
    uint8_t type;
    uint8_t length;
} MadtEntryHeader;

typedef struct PACKED {
    MadtEntryHeader header;
    uint8_t ioapic_id;
    uint8_t reserved;
    uint32_t ioapic_address;
    uint32_t gsi_base;
} MadtIoapic;

typedef struct PACKED {
    MadtEntryHeader header;
    uint8_t bus;
    uint8_t source;
    uint32_t gsi;
    uint16_t flags;
} MadtIso;

bool acpi_find_lapic_address(const uint8_t *mbi, uint64_t *out_addr);
bool acpi_find_ioapic(const uint8_t *mbi, uintptr_t *out_addr, uint32_t *out_gsi_base);
bool acpi_find_iso(const uint8_t *mbi, uint8_t irq_source, uint32_t *out_gsi, uint16_t *out_flags);

#endif
