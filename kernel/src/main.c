#include "smos/kernel.h"
#include "smos/arch/x86_64/arch.h"
#include "smos/console/console.h"
#include "smos/drivers/framebuffer.h"
#include "smos/drivers/uart.h"
#include "smos/drivers/vga.h"
#include "smos/drivers/xhci.h"
#include "smos/io.h"
#include "smos/memory/memory.h"
#include "smos/scheduler/scheduler.h"
#include "smos/shell/shell.h"

void *kmemset(void *dst, int value, size_t len) {
    uint8_t *out = dst;
    while (len-- != 0) {
        *out++ = (uint8_t)value;
    }
    return dst;
}

void *kmemcpy(void *dst, const void *src, size_t len) {
    uint8_t *out = dst;
    const uint8_t *in = src;
    while (len-- != 0) {
        *out++ = *in++;
    }
    return dst;
}

int kmemcmp(const void *lhs, const void *rhs, size_t len) {
    const uint8_t *a = lhs;
    const uint8_t *b = rhs;
    for (size_t i = 0; i < len; ++i) {
        if (a[i] != b[i]) {
            return (int)a[i] - (int)b[i];
        }
    }
    return 0;
}

void kvprint(const char *fmt, va_list args) {
    console_vprintf(fmt, args);
}

void kprint(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    kvprint(fmt, args);
    va_end(args);
}

void kpanic(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    kprint("[PANIC] ");
    kvprint(fmt, args);
    kprint("\n");
    va_end(args);

    for (;;) {
        hlt();
    }
}

void kernel_main(const uint8_t *mbi) {
    vga_init();
    framebuffer_init_from_multiboot(mbi);
    uart_init();
    kprint("CSMOS kernel booting...\n");

    arch_x86_64_init(mbi);
    kprint("CPU: GDT, IDT, LAPIC ready\n");

    memory_init(mbi);
    kprint("Memory manager initialized\n");

    scheduler_init();
    kprint("RTOS scheduler initialized\n");

    kprint("Boot complete.\n");
    sti();

    kprint("xHCI init...\n");
    if (xhci_init()) {
        kprint("USB keyboard available\n");
    } else {
        kprint("USB keyboard not available\n");
    }

    shell_run();

    for (;;) {
        hlt();
    }
}
