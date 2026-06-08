#ifndef SMOS_CONSOLE_CONSOLE_H
#define SMOS_CONSOLE_CONSOLE_H

#include <stdarg.h>

void console_putc(char ch);
void console_write(const char *text);
void console_clear(void);
void console_backspace(void);
void console_vprintf(const char *fmt, va_list args);
void console_printf(const char *fmt, ...);

#endif
