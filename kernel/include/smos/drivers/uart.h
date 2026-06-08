#ifndef SMOS_DRIVERS_UART_H
#define SMOS_DRIVERS_UART_H

#include <stdbool.h>
#include <stdarg.h>
#include <stdint.h>

void uart_init(void);
void uart_putc(char ch);
void uart_write(const char *text);
bool uart_try_getc(char *out);
void uart_vprintf(const char *fmt, va_list args);
void uart_printf(const char *fmt, ...);

#endif
