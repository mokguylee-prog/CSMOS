#include "smos/arch/x86_64/arch.h"
#include "smos/arch/x86_64/acpi.h"
#include "smos/arch/x86_64/gdt.h"
#include "smos/arch/x86_64/idt.h"
#include "smos/arch/x86_64/ioapic.h"
#include "smos/arch/x86_64/lapic.h"
#include "smos/arch/x86_64/pic.h"
#include "smos/drivers/ps2_keyboard.h"
#include "smos/io.h"
#include "smos/kernel.h"

#define LAPIC_DEFAULT 0xFEE00000ULL

void arch_x86_64_init(const uint8_t *mbi) {
    uint64_t lapic_addr = LAPIC_DEFAULT;
    uintptr_t ioapic_addr = 0;
    uint32_t gsi_base = 0;

    gdt_init();
    idt_init();

    pic_remap(0x20, 0x28);
    pic_mask_all();

    (void)acpi_find_lapic_address(mbi, &lapic_addr);
    lapic_init(lapic_addr);

    if (acpi_find_ioapic(mbi, &ioapic_addr, &gsi_base)) {
        ioapic_init(ioapic_addr, gsi_base);
    }

    idt_register_handler(32, lapic_timer_handler);

    ps2_keyboard_init();
    idt_register_handler(33, ps2_keyboard_handler);
    ioapic_unmask_irq(1);

    sti();
    kprint("Arch: x86_64 init complete, PS/2 keyboard ready\n");
}
