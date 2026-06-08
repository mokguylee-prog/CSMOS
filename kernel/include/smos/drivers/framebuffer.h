#ifndef SMOS_DRIVERS_FRAMEBUFFER_H
#define SMOS_DRIVERS_FRAMEBUFFER_H

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uintptr_t address;
    uint32_t pitch;
    uint32_t width;
    uint32_t height;
    uint8_t bpp;
    uint8_t red_position;
    uint8_t red_mask_size;
    uint8_t green_position;
    uint8_t green_mask_size;
    uint8_t blue_position;
    uint8_t blue_mask_size;
} FramebufferInfo;

bool framebuffer_init_from_multiboot(const uint8_t *mbi);
bool framebuffer_init(const FramebufferInfo *info);
bool framebuffer_is_ready(void);
void framebuffer_putc(char ch);
void framebuffer_write(const char *text);
void framebuffer_clear(void);
void framebuffer_backspace(void);
void framebuffer_vprintf(const char *fmt, va_list args);
void framebuffer_printf(const char *fmt, ...);

#endif
