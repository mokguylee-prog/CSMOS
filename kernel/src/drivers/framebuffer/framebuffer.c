#include "smos/drivers/framebuffer.h"
#include "smos/compiler.h"
#include "smos/drivers/framebuffer_font.h"
#include "smos/sync/mutex.h"

#include <stddef.h>
#include <stdint.h>

#define MB2_TAG_FRAMEBUFFER 8U
#define MB2_FRAMEBUFFER_TYPE_RGB 1U
#define MAX_IDENTITY_MAPPED_ADDR 0x100000000ULL
#define DEFAULT_FG_R 0xe6U
#define DEFAULT_FG_G 0xedU
#define DEFAULT_FG_B 0xf3U
#define DEFAULT_BG_R 0x0bU
#define DEFAULT_BG_G 0x0dU
#define DEFAULT_BG_B 0x12U

typedef struct {
    uint32_t total_size;
    uint32_t reserved;
} Mb2Header;

typedef struct {
    uint32_t type;
    uint32_t size;
} Mb2Tag;

typedef struct PACKED {
    uint32_t type;
    uint32_t size;
    uint64_t address;
    uint32_t pitch;
    uint32_t width;
    uint32_t height;
    uint8_t bpp;
    uint8_t framebuffer_type;
    uint16_t reserved;
    uint8_t red_position;
    uint8_t red_mask_size;
    uint8_t green_position;
    uint8_t green_mask_size;
    uint8_t blue_position;
    uint8_t blue_mask_size;
} Mb2FramebufferTag;

static KMutex fb_lock = KMUTEX_INITIALIZER;
static FramebufferInfo fb;
static const BitmapFont *font = &d2coding_font;
static uint32_t columns;
static uint32_t rows;
static uint32_t bytes_per_pixel;
static uint32_t fg_color;
static uint32_t bg_color;
static uint32_t cursor_col;
static uint32_t cursor_row;
static bool ready;

static uint32_t scale_component(uint8_t value, uint8_t mask_size) {
    if (mask_size == 0) {
        return 0;
    }
    if (mask_size >= 32U) {
        return value == 0 ? 0 : UINT32_MAX;
    }
    uint32_t max = (1U << mask_size) - 1U;
    return ((uint32_t)value * max + 127U) / 255U;
}

static uint32_t make_color(uint8_t red, uint8_t green, uint8_t blue) {
    return (scale_component(red, fb.red_mask_size) << fb.red_position)
        | (scale_component(green, fb.green_mask_size) << fb.green_position)
        | (scale_component(blue, fb.blue_mask_size) << fb.blue_position);
}

static volatile uint8_t *pixel_address(uint32_t x, uint32_t y) {
    return (volatile uint8_t *)(fb.address + (uintptr_t)y * fb.pitch + (uintptr_t)x * bytes_per_pixel);
}

static void put_pixel(uint32_t x, uint32_t y, uint32_t color) {
    volatile uint8_t *pixel = pixel_address(x, y);
    if (bytes_per_pixel == 4U) {
        *(volatile uint32_t *)pixel = color;
    } else {
        pixel[0] = (uint8_t)(color >> 0);
        pixel[1] = (uint8_t)(color >> 8);
        pixel[2] = (uint8_t)(color >> 16);
    }
}

static void clear_pixel_rows(uint32_t start_y, uint32_t count) {
    uint32_t end_y = start_y + count;
    if (end_y > fb.height) {
        end_y = fb.height;
    }

    for (uint32_t y = start_y; y < end_y; ++y) {
        for (uint32_t x = 0; x < fb.width; ++x) {
            put_pixel(x, y, bg_color);
        }
    }
}

static void clear_cell(uint32_t cell_col, uint32_t cell_row) {
    uint32_t start_x = cell_col * font->width;
    uint32_t start_y = cell_row * font->height;

    for (uint32_t y = 0; y < font->height; ++y) {
        for (uint32_t x = 0; x < font->width; ++x) {
            put_pixel(start_x + x, start_y + y, bg_color);
        }
    }
}

static const uint16_t *glyph_rows(char ch) {
    uint32_t code = (uint8_t)ch;
    if (code < font->first || code >= font->first + font->count) {
        code = (uint32_t)'?';
    }
    return font->rows + (code - font->first) * font->height;
}

static void draw_glyph(char ch, uint32_t cell_col, uint32_t cell_row) {
    const uint16_t *glyph = glyph_rows(ch);
    uint32_t start_x = cell_col * font->width;
    uint32_t start_y = cell_row * font->height;

    for (uint32_t y = 0; y < font->height; ++y) {
        uint16_t mask = glyph[y];
        for (uint32_t x = 0; x < font->width; ++x) {
            uint32_t color = (mask & (uint16_t)(1U << (15U - x))) != 0 ? fg_color : bg_color;
            put_pixel(start_x + x, start_y + y, color);
        }
    }
}

static void scroll(void) {
    uint8_t *base = (uint8_t *)fb.address;
    uint32_t glyph_height = font->height;
    uint32_t visible_bytes = fb.width * bytes_per_pixel;

    for (uint32_t y = 0; y + glyph_height < fb.height; ++y) {
        uint8_t *dst = base + (uintptr_t)y * fb.pitch;
        const uint8_t *src = base + (uintptr_t)(y + glyph_height) * fb.pitch;
        for (uint32_t i = 0; i < visible_bytes; ++i) {
            dst[i] = src[i];
        }
    }

    clear_pixel_rows(fb.height - glyph_height, glyph_height);
    cursor_row = rows - 1U;
}

static void newline(void) {
    cursor_col = 0;
    cursor_row++;
    if (cursor_row >= rows) {
        scroll();
    }
}

static void putc_raw(char ch) {
    if (ch == '\r') {
        return;
    }
    if (ch == '\n') {
        newline();
        return;
    }
    if (ch == '\t') {
        do {
            putc_raw(' ');
        } while ((cursor_col & 3U) != 0);
        return;
    }

    clear_cell(cursor_col, cursor_row);
    draw_glyph(ch, cursor_col, cursor_row);
    cursor_col++;
    if (cursor_col >= columns) {
        newline();
    }
}

static bool framebuffer_range_is_mapped(const FramebufferInfo *info) {
    uint64_t size = (uint64_t)info->pitch * info->height;
    return (uint64_t)info->address < MAX_IDENTITY_MAPPED_ADDR
        && size <= MAX_IDENTITY_MAPPED_ADDR
        && (uint64_t)info->address + size <= MAX_IDENTITY_MAPPED_ADDR;
}

bool framebuffer_init(const FramebufferInfo *info) {
    if (info == NULL || info->address == 0 || info->width == 0 || info->height == 0) {
        return false;
    }
    if ((info->bpp != 24U && info->bpp != 32U) || !framebuffer_range_is_mapped(info)) {
        return false;
    }
    if (info->pitch < info->width * (info->bpp / 8U)) {
        return false;
    }

    KMutexGuard guard = kmutex_lock(&fb_lock);
    fb = *info;
    bytes_per_pixel = fb.bpp / 8U;
    columns = fb.width / font->width;
    rows = fb.height / font->height;
    cursor_col = 0;
    cursor_row = 0;

    if (columns == 0 || rows == 0) {
        ready = false;
        kmutex_unlock(&guard);
        return false;
    }

    fg_color = make_color(DEFAULT_FG_R, DEFAULT_FG_G, DEFAULT_FG_B);
    bg_color = make_color(DEFAULT_BG_R, DEFAULT_BG_G, DEFAULT_BG_B);
    ready = true;
    clear_pixel_rows(0, fb.height);
    kmutex_unlock(&guard);
    return true;
}

bool framebuffer_init_from_multiboot(const uint8_t *mbi) {
    if (mbi == NULL) {
        return false;
    }

    const Mb2Header *header = (const Mb2Header *)mbi;
    size_t offset = 8;
    while (offset + sizeof(Mb2Tag) <= header->total_size) {
        const Mb2Tag *tag = (const Mb2Tag *)(mbi + offset);
        if (tag->type == 0) {
            break;
        }
        if (tag->size < sizeof(Mb2Tag)) {
            break;
        }

        if (tag->type == MB2_TAG_FRAMEBUFFER && tag->size >= sizeof(Mb2FramebufferTag)) {
            const Mb2FramebufferTag *fb_tag = (const Mb2FramebufferTag *)tag;
            if (fb_tag->framebuffer_type != MB2_FRAMEBUFFER_TYPE_RGB) {
                return false;
            }

            FramebufferInfo info = {
                .address = (uintptr_t)fb_tag->address,
                .pitch = fb_tag->pitch,
                .width = fb_tag->width,
                .height = fb_tag->height,
                .bpp = fb_tag->bpp,
                .red_position = fb_tag->red_position,
                .red_mask_size = fb_tag->red_mask_size,
                .green_position = fb_tag->green_position,
                .green_mask_size = fb_tag->green_mask_size,
                .blue_position = fb_tag->blue_position,
                .blue_mask_size = fb_tag->blue_mask_size,
            };
            return framebuffer_init(&info);
        }

        offset += (tag->size + 7U) & ~7U;
    }

    return false;
}

bool framebuffer_is_ready(void) {
    return ready;
}

void framebuffer_putc(char ch) {
    if (!ready) {
        return;
    }

    KMutexGuard guard = kmutex_lock(&fb_lock);
    putc_raw(ch);
    kmutex_unlock(&guard);
}

void framebuffer_write(const char *text) {
    if (!ready || text == NULL) {
        return;
    }

    KMutexGuard guard = kmutex_lock(&fb_lock);
    for (const char *p = text; *p != '\0'; ++p) {
        putc_raw(*p);
    }
    kmutex_unlock(&guard);
}

void framebuffer_clear(void) {
    if (!ready) {
        return;
    }

    KMutexGuard guard = kmutex_lock(&fb_lock);
    clear_pixel_rows(0, fb.height);
    cursor_col = 0;
    cursor_row = 0;
    kmutex_unlock(&guard);
}

void framebuffer_backspace(void) {
    if (!ready) {
        return;
    }

    KMutexGuard guard = kmutex_lock(&fb_lock);
    if (cursor_col == 0) {
        if (cursor_row == 0) {
            kmutex_unlock(&guard);
            return;
        }
        cursor_row--;
        cursor_col = columns - 1U;
    } else {
        cursor_col--;
    }
    clear_cell(cursor_col, cursor_row);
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

void framebuffer_vprintf(const char *fmt, va_list args) {
    if (!ready || fmt == NULL) {
        return;
    }

    KMutexGuard guard = kmutex_lock(&fb_lock);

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

void framebuffer_printf(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    framebuffer_vprintf(fmt, args);
    va_end(args);
}
