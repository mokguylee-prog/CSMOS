#ifndef SMOS_DRIVERS_FRAMEBUFFER_FONT_H
#define SMOS_DRIVERS_FRAMEBUFFER_FONT_H

#include <stdint.h>

typedef struct {
    uint32_t width;
    uint32_t height;
    uint32_t first;
    uint32_t count;
    const uint16_t *rows;
} BitmapFont;

extern const BitmapFont d2coding_font;

#endif
