#ifndef SMOS_DRIVERS_VGA_H
#define SMOS_DRIVERS_VGA_H

#include <stdarg.h>

void vga_init(void);
void vga_putc(char ch);
void vga_write(const char *text);
void vga_clear(void);
void vga_backspace(void);
void vga_vprintf(const char *fmt, va_list args);
void vga_printf(const char *fmt, ...);

#endif
