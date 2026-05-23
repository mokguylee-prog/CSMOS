#ifndef SMOS_KERNEL_H
#define SMOS_KERNEL_H

#include <stdarg.h>
#include <stdint.h>
#include <stddef.h>
#include "smos/compiler.h"

void kernel_main(const uint8_t *mbi) NORETURN;
void kpanic(const char *fmt, ...) NORETURN;
void kprint(const char *fmt, ...);
void kvprint(const char *fmt, va_list args);
void *kmemset(void *dst, int value, size_t len);
void *kmemcpy(void *dst, const void *src, size_t len);
int kmemcmp(const void *lhs, const void *rhs, size_t len);

#endif
