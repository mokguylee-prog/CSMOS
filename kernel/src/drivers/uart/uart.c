#include "smos/drivers/uart.h"
#include "smos/io.h"
#include "smos/sync/mutex.h"

#include <stdbool.h>
#include <stddef.h>

#define COM1 0x3F8

static KMutex serial_lock = KMUTEX_INITIALIZER;
static bool serial_ready = false;

static bool transmit_empty(void) {
    return (inb(COM1 + 5) & 0x20) != 0;
}

static bool data_ready(void) {
    return (inb(COM1 + 5) & 0x01) != 0;
}

static void uart_write_raw(char ch) {
    while (!transmit_empty()) {
        cpu_relax();
    }
    outb(COM1, (uint8_t)ch);
}

void uart_init(void) {
    KMutexGuard guard = kmutex_lock(&serial_lock);

    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x80);
    outb(COM1 + 0, 0x03);
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03);
    outb(COM1 + 2, 0xC7);
    outb(COM1 + 4, 0x0B);

    serial_ready = true;
    kmutex_unlock(&guard);
}

void uart_putc(char ch) {
    if (!serial_ready) {
        return;
    }

    KMutexGuard guard = kmutex_lock(&serial_lock);
    if (ch == '\n') {
        uart_write_raw('\r');
    }
    uart_write_raw(ch);
    kmutex_unlock(&guard);
}

void uart_write(const char *text) {
    if (!serial_ready || text == NULL) {
        return;
    }

    KMutexGuard guard = kmutex_lock(&serial_lock);
    for (const char *p = text; *p != '\0'; ++p) {
        if (*p == '\n') {
            uart_write_raw('\r');
        }
        uart_write_raw(*p);
    }
    kmutex_unlock(&guard);
}

bool uart_try_getc(char *out) {
    if (!serial_ready || out == NULL) {
        return false;
    }

    KMutexGuard guard = kmutex_lock(&serial_lock);
    if (!data_ready()) {
        kmutex_unlock(&guard);
        return false;
    }

    *out = (char)inb(COM1);
    kmutex_unlock(&guard);
    return true;
}

static void print_unsigned(uint64_t value, unsigned base, unsigned width, char pad) {
    static const char digits[] = "0123456789abcdef";
    char buf[32];
    size_t pos = 0;

    if (value == 0) {
        buf[pos++] = '0';
    } else {
        while (value != 0 && pos < sizeof(buf)) {
            buf[pos++] = digits[value % base];
            value /= base;
        }
    }

    while (pos < width) {
        uart_write_raw(pad);
        --width;
    }
    while (pos != 0) {
        uart_write_raw(buf[--pos]);
    }
}

static void print_signed(int64_t value) {
    if (value < 0) {
        uart_write_raw('-');
        print_unsigned((uint64_t)(-value), 10, 0, ' ');
    } else {
        print_unsigned((uint64_t)value, 10, 0, ' ');
    }
}

void uart_vprintf(const char *fmt, va_list args) {
    if (!serial_ready || fmt == NULL) {
        return;
    }

    KMutexGuard guard = kmutex_lock(&serial_lock);

    for (const char *p = fmt; *p != '\0'; ++p) {
        if (*p != '%') {
            if (*p == '\n') {
                uart_write_raw('\r');
            }
            uart_write_raw(*p);
            continue;
        }

        ++p;
        char pad = ' ';
        unsigned width = 0;
        bool long_long = false;

        if (*p == '0') {
            pad = '0';
            ++p;
        }
        while (*p >= '0' && *p <= '9') {
            width = width * 10U + (unsigned)(*p - '0');
            ++p;
        }
        if (*p == 'l') {
            ++p;
            if (*p == 'l') {
                long_long = true;
                ++p;
            }
        }

        switch (*p) {
        case '%':
            uart_write_raw('%');
            break;
        case 'c':
            uart_write_raw((char)va_arg(args, int));
            break;
        case 's': {
            const char *s = va_arg(args, const char *);
            if (s == NULL) {
                s = "(null)";
            }
            while (*s != '\0') {
                uart_write_raw(*s++);
            }
            break;
        }
        case 'd':
        case 'i':
            print_signed(long_long ? va_arg(args, long long) : va_arg(args, int));
            break;
        case 'u':
            print_unsigned(long_long ? va_arg(args, unsigned long long) : va_arg(args, unsigned int), 10, width, pad);
            break;
        case 'x':
            print_unsigned(long_long ? va_arg(args, unsigned long long) : va_arg(args, unsigned int), 16, width, pad);
            break;
        case 'p':
            uart_write_raw('0');
            uart_write_raw('x');
            print_unsigned((uintptr_t)va_arg(args, void *), 16, sizeof(uintptr_t) * 2U, '0');
            break;
        default:
            uart_write_raw('%');
            uart_write_raw(*p);
            break;
        }
    }

    kmutex_unlock(&guard);
}

void uart_printf(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    uart_vprintf(fmt, args);
    va_end(args);
}
