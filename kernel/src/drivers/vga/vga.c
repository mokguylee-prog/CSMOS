#include "smos/drivers/vga.h"
#include "smos/sync/mutex.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VGA_WIDTH 80U
#define VGA_HEIGHT 25U
#define VGA_BUFFER ((volatile uint16_t *)0xB8000)
#define VGA_COLOR 0x0FU

static KMutex vga_lock = KMUTEX_INITIALIZER;
static size_t row;
static size_t col;
static bool ready;

static uint16_t vga_entry(char ch) {
    return (uint16_t)ch | (uint16_t)(VGA_COLOR << 8);
}

static void clear_row(size_t y) {
    for (size_t x = 0; x < VGA_WIDTH; ++x) {
        VGA_BUFFER[y * VGA_WIDTH + x] = vga_entry(' ');
    }
}

static void scroll(void) {
    for (size_t y = 1; y < VGA_HEIGHT; ++y) {
        for (size_t x = 0; x < VGA_WIDTH; ++x) {
            VGA_BUFFER[(y - 1) * VGA_WIDTH + x] = VGA_BUFFER[y * VGA_WIDTH + x];
        }
    }
    clear_row(VGA_HEIGHT - 1);
    row = VGA_HEIGHT - 1;
}

static void putc_raw(char ch) {
    if (ch == '\r') {
        return;
    }
    if (ch == '\n') {
        col = 0;
        row++;
    } else {
        VGA_BUFFER[row * VGA_WIDTH + col] = vga_entry(ch);
        col++;
        if (col >= VGA_WIDTH) {
            col = 0;
            row++;
        }
    }

    if (row >= VGA_HEIGHT) {
        scroll();
    }
}

void vga_init(void) {
    KMutexGuard guard = kmutex_lock(&vga_lock);
    row = 0;
    col = 0;
    for (size_t y = 0; y < VGA_HEIGHT; ++y) {
        clear_row(y);
    }
    ready = true;
    kmutex_unlock(&guard);
}

void vga_putc(char ch) {
    if (!ready) {
        return;
    }

    KMutexGuard guard = kmutex_lock(&vga_lock);
    putc_raw(ch);
    kmutex_unlock(&guard);
}

void vga_write(const char *text) {
    if (!ready || text == NULL) {
        return;
    }

    KMutexGuard guard = kmutex_lock(&vga_lock);
    for (const char *p = text; *p != '\0'; ++p) {
        putc_raw(*p);
    }
    kmutex_unlock(&guard);
}

void vga_clear(void) {
    if (!ready) {
        return;
    }

    KMutexGuard guard = kmutex_lock(&vga_lock);
    for (size_t y = 0; y < VGA_HEIGHT; ++y) {
        clear_row(y);
    }
    row = 0;
    col = 0;
    kmutex_unlock(&guard);
}

void vga_backspace(void) {
    if (!ready) {
        return;
    }

    KMutexGuard guard = kmutex_lock(&vga_lock);
    if (col == 0) {
        if (row == 0) {
            kmutex_unlock(&guard);
            return;
        }
        row--;
        col = VGA_WIDTH - 1U;
    } else {
        col--;
    }
    VGA_BUFFER[row * VGA_WIDTH + col] = vga_entry(' ');
    kmutex_unlock(&guard);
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
        putc_raw(pad);
        --width;
    }
    while (pos != 0) {
        putc_raw(buf[--pos]);
    }
}

static void print_signed(int64_t value) {
    if (value < 0) {
        putc_raw('-');
        print_unsigned((uint64_t)(-value), 10, 0, ' ');
    } else {
        print_unsigned((uint64_t)value, 10, 0, ' ');
    }
}

void vga_vprintf(const char *fmt, va_list args) {
    if (!ready || fmt == NULL) {
        return;
    }

    KMutexGuard guard = kmutex_lock(&vga_lock);

    for (const char *p = fmt; *p != '\0'; ++p) {
        if (*p != '%') {
            putc_raw(*p);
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
            putc_raw('%');
            break;
        case 'c':
            putc_raw((char)va_arg(args, int));
            break;
        case 's': {
            const char *s = va_arg(args, const char *);
            if (s == NULL) {
                s = "(null)";
            }
            while (*s != '\0') {
                putc_raw(*s++);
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
            putc_raw('0');
            putc_raw('x');
            print_unsigned((uintptr_t)va_arg(args, void *), 16, sizeof(uintptr_t) * 2U, '0');
            break;
        default:
            putc_raw('%');
            putc_raw(*p);
            break;
        }
    }

    kmutex_unlock(&guard);
}

void vga_printf(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vga_vprintf(fmt, args);
    va_end(args);
}
