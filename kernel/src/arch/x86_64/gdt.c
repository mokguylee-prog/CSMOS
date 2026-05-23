#include "smos/arch/x86_64/gdt.h"
#include "smos/compiler.h"
#include "smos/kernel.h"

#include <stdint.h>

#define DOUBLE_FAULT_IST_INDEX 0
#define DF_STACK_SIZE (4096U * 5U)

typedef struct PACKED {
    uint16_t limit;
    uint64_t base;
} DescriptorTablePointer;

typedef struct PACKED {
    uint32_t reserved0;
    uint64_t rsp[3];
    uint64_t reserved1;
    uint64_t ist[7];
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iomap_base;
} TaskStateSegment;

typedef struct PACKED {
    uint16_t limit0;
    uint16_t base0;
    uint8_t base1;
    uint8_t access;
    uint8_t granularity;
    uint8_t base2;
} GdtEntry;

typedef struct PACKED {
    uint16_t limit0;
    uint16_t base0;
    uint8_t base1;
    uint8_t access;
    uint8_t flags_limit1;
    uint8_t base2;
    uint32_t base3;
    uint32_t reserved;
} TssDescriptor;

typedef struct PACKED {
    GdtEntry null;
    GdtEntry code;
    GdtEntry data;
    TssDescriptor tss;
} Gdt;

static uint8_t df_stack[DF_STACK_SIZE] ALIGNED(16);
static TaskStateSegment tss;
static Gdt gdt;

static GdtEntry gdt_entry(uint8_t access, uint8_t granularity) {
    GdtEntry entry = {
        .limit0 = 0,
        .base0 = 0,
        .base1 = 0,
        .access = access,
        .granularity = granularity,
        .base2 = 0,
    };
    return entry;
}

static TssDescriptor tss_descriptor(uintptr_t base, uint32_t limit) {
    TssDescriptor desc = {
        .limit0 = (uint16_t)(limit & 0xFFFF),
        .base0 = (uint16_t)(base & 0xFFFF),
        .base1 = (uint8_t)((base >> 16) & 0xFF),
        .access = 0x89,
        .flags_limit1 = (uint8_t)((limit >> 16) & 0x0F),
        .base2 = (uint8_t)((base >> 24) & 0xFF),
        .base3 = (uint32_t)(base >> 32),
        .reserved = 0,
    };
    return desc;
}

void gdt_init(void) {
    kmemset(&tss, 0, sizeof(tss));
    tss.ist[DOUBLE_FAULT_IST_INDEX] = (uint64_t)(uintptr_t)(df_stack + sizeof(df_stack));
    tss.iomap_base = sizeof(tss);

    kmemset(&gdt, 0, sizeof(gdt));
    gdt.code = gdt_entry(0x9A, 0x20);
    gdt.data = gdt_entry(0x92, 0x00);
    gdt.tss = tss_descriptor((uintptr_t)&tss, sizeof(tss) - 1);

    DescriptorTablePointer gdtr = {
        .limit = sizeof(gdt) - 1,
        .base = (uint64_t)(uintptr_t)&gdt,
    };

    __asm__ volatile("lgdt %0" : : "m"(gdtr) : "memory");
    __asm__ volatile(
        "pushq $0x08\n"
        "leaq 1f(%%rip), %%rax\n"
        "pushq %%rax\n"
        "lretq\n"
        "1:\n"
        "movw $0x10, %%ax\n"
        "movw %%ax, %%ds\n"
        "movw %%ax, %%es\n"
        "movw %%ax, %%ss\n"
        "movw %%ax, %%fs\n"
        "movw %%ax, %%gs\n"
        :
        :
        : "rax", "memory");

    uint16_t tss_selector = 0x18;
    __asm__ volatile("ltr %0" : : "r"(tss_selector));
}
