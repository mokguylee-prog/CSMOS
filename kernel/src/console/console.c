#include "smos/console/console.h"

#include "smos/drivers/framebuffer.h"
#include "smos/drivers/uart.h"
#include "smos/drivers/vga.h"

void console_putc(char ch) {
    uart_putc(ch);
    vga_putc(ch);
    framebuffer_putc(ch);
}

void console_write(const char *text) {
    uart_write(text);
    vga_write(text);
    framebuffer_write(text);
}

void console_clear(void) {
    uart_write("\x1b[2J\x1b[H");
    vga_clear();
    framebuffer_clear();
}

void console_backspace(void) {
    uart_write("\b \b");
    vga_backspace();
    framebuffer_backspace();
}

void console_vprintf(const char *fmt, va_list args) {
    va_list vga_args;
    va_list fb_args;
    va_copy(vga_args, args);
    va_copy(fb_args, args);
    uart_vprintf(fmt, args);
    vga_vprintf(fmt, vga_args);
    framebuffer_vprintf(fmt, fb_args);
    va_end(vga_args);
    va_end(fb_args);
}

void console_printf(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    console_vprintf(fmt, args);
    va_end(args);
}
