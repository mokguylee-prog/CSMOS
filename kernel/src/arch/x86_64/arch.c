#include "smos/arch/x86_64/arch.h"
#include "smos/arch/x86_64/acpi.h"
#include "smos/arch/x86_64/gdt.h"
#include "smos/arch/x86_64/idt.h"
#include "smos/arch/x86_64/lapic.h"

#define LAPIC_DEFAULT 0xFEE00000ULL

void arch_x86_64_init(const uint8_t *mbi) {
    uint64_t lapic_addr = LAPIC_DEFAULT;

    gdt_init();
    idt_init();

    (void)acpi_find_lapic_address(mbi, &lapic_addr);
    lapic_init(lapic_addr);
}
