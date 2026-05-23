#include "smos/arch/x86_64/idt.h"
#include "smos/arch/x86_64/lapic.h"
#include "smos/io.h"
#include "smos/kernel.h"
#include "smos/scheduler/scheduler.h"

#include <stdint.h>

#define IDT_PRESENT 0x80
#define IDT_INTERRUPT_GATE 0x0E
#define KERNEL_CODE_SELECTOR 0x08
#define DOUBLE_FAULT_IST 1

typedef struct __attribute__((packed)) {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t ist;
    uint8_t type_attr;
    uint16_t offset_mid;
    uint32_t offset_high;
    uint32_t zero;
} IdtEntry;

typedef struct __attribute__((packed)) {
    uint16_t limit;
    uint64_t base;
} IdtPointer;

extern void isr_breakpoint(void);
extern void isr_page_fault(void);
extern void isr_double_fault(void);
extern void isr_timer(void);

static IdtEntry idt[256];

static void idt_set_gate(uint8_t vector, void (*handler)(void), uint8_t ist) {
    uint64_t addr = (uint64_t)(uintptr_t)handler;
    idt[vector].offset_low = (uint16_t)(addr & 0xFFFF);
    idt[vector].selector = KERNEL_CODE_SELECTOR;
    idt[vector].ist = ist & 0x7;
    idt[vector].type_attr = IDT_PRESENT | IDT_INTERRUPT_GATE;
    idt[vector].offset_mid = (uint16_t)((addr >> 16) & 0xFFFF);
    idt[vector].offset_high = (uint32_t)(addr >> 32);
    idt[vector].zero = 0;
}

void idt_init(void) {
    kmemset(idt, 0, sizeof(idt));
    idt_set_gate(3, isr_breakpoint, 0);
    idt_set_gate(8, isr_double_fault, DOUBLE_FAULT_IST);
    idt_set_gate(14, isr_page_fault, 0);
    idt_set_gate(32, isr_timer, 0);

    IdtPointer idtr = {
        .limit = sizeof(idt) - 1,
        .base = (uint64_t)(uintptr_t)idt,
    };
    __asm__ volatile("lidt %0" : : "m"(idtr) : "memory");
}

void isr_dispatch(uint64_t vector, uint64_t error_code, void *registers) {
    (void)registers;

    switch (vector) {
    case 3:
        kprint("EXCEPTION: BREAKPOINT\n");
        return;
    case 8:
        kpanic("EXCEPTION: DOUBLE FAULT error=0x%llx", (unsigned long long)error_code);
    case 14:
        kpanic("EXCEPTION: PAGE FAULT addr=0x%llx error=0x%llx",
               (unsigned long long)read_cr2(),
               (unsigned long long)error_code);
    case 32:
        lapic_end_of_interrupt();
        scheduler_tick();
        return;
    default:
        kpanic("Unhandled interrupt vector=%llu error=0x%llx",
               (unsigned long long)vector,
               (unsigned long long)error_code);
    }
}
