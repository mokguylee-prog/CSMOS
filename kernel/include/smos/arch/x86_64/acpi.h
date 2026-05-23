#ifndef SMOS_ARCH_X86_64_ACPI_H
#define SMOS_ARCH_X86_64_ACPI_H

#include <stdbool.h>
#include <stdint.h>

bool acpi_find_lapic_address(const uint8_t *mbi, uint64_t *out_addr);

#endif
