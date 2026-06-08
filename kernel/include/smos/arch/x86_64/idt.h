#ifndef SMOS_ARCH_X86_64_IDT_H
#define SMOS_ARCH_X86_64_IDT_H

#include <stdint.h>

#define IRQ_BASE 32U
#define IRQ_COUNT 16U

typedef void (*irq_handler_t)(void *registers);

void idt_init(void);
void idt_register_handler(uint8_t vector, irq_handler_t handler);
void isr_dispatch(uint64_t vector, uint64_t error_code, void *registers);

#endif
