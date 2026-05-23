#ifndef SMOS_ARCH_X86_64_IDT_H
#define SMOS_ARCH_X86_64_IDT_H

#include <stdint.h>

void idt_init(void);
void isr_dispatch(uint64_t vector, uint64_t error_code, void *registers);

#endif
