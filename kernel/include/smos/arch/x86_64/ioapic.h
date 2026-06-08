#ifndef SMOS_ARCH_X86_64_IOAPIC_H
#define SMOS_ARCH_X86_64_IOAPIC_H

#include <stdint.h>

void ioapic_init(uintptr_t ioapic_addr, uint32_t gsi_base);
void ioapic_unmask_irq(uint8_t irq);

#endif
