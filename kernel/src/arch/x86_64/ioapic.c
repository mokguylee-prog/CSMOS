#include "smos/arch/x86_64/ioapic.h"
#include "smos/arch/x86_64/acpi.h"
#include "smos/kernel.h"

#include <stdint.h>

#define IOAPIC_IOREGSEL 0x00
#define IOAPIC_IOREGWIN 0x10

#define IOAPIC_REG_ID   0x00
#define IOAPIC_REG_VER  0x01
#define IOAPIC_REG_REDIR_BASE 0x10

#define IRQ_BASE 32U

static volatile uint32_t *ioapic_base;

static uint32_t ioapic_read(uint32_t reg) {
    *(volatile uint32_t *)((uintptr_t)ioapic_base + IOAPIC_IOREGSEL) = reg;
    return *(volatile uint32_t *)((uintptr_t)ioapic_base + IOAPIC_IOREGWIN);
}

static void ioapic_write(uint32_t reg, uint32_t value) {
    *(volatile uint32_t *)((uintptr_t)ioapic_base + IOAPIC_IOREGSEL) = reg;
    *(volatile uint32_t *)((uintptr_t)ioapic_base + IOAPIC_IOREGWIN) = value;
}

static void ioapic_set_redir(uint8_t irq, uint8_t vector, uint16_t flags, bool masked) {
    uint32_t reg_index = IOAPIC_REG_REDIR_BASE + irq * 2;
    uint32_t low = vector;
    low |= (uint32_t)(flags & 0x3) << 13;
    if (flags & (1U << 1)) {
        low |= (1U << 15);
    }
    if (masked) {
        low |= (1U << 16);
    }
    uint32_t high = 0;
    ioapic_write(reg_index, low);
    ioapic_write(reg_index + 1, high);
}

void ioapic_unmask_irq(uint8_t irq) {
    uint32_t reg_index = IOAPIC_REG_REDIR_BASE + irq * 2;
    uint32_t low = ioapic_read(reg_index);
    low &= ~(1U << 16);
    ioapic_write(reg_index, low);
    kprint("IOAPIC: unmasked IRQ%u\n", irq);
}

void ioapic_init(uintptr_t ioapic_addr, uint32_t gsi_base) {
    (void)gsi_base;
    ioapic_base = (volatile uint32_t *)ioapic_addr;

    uint32_t ver = ioapic_read(IOAPIC_REG_VER);
    uint32_t max_redir = (ver >> 16) & 0xFF;
    kprint("IOAPIC: version=0x%02x max_redir=%u\n", ver & 0xFF, max_redir);

    for (uint8_t irq = 0; irq <= 15 && (uint32_t)irq <= max_redir; ++irq) {
        uint8_t vector = IRQ_BASE + irq;
        bool masked = (irq != 0);
        ioapic_set_redir(irq, vector, 0, masked);
        kprint("IOAPIC: IRQ%u -> vector %u%s\n",
               irq, vector, masked ? " (masked)" : "");
    }
}
