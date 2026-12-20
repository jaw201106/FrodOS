#include <stdint.h>
#include <stddef.h>
#include "shell.h"
#include "font8x8.h"

#define GLYPH_W     8
#define GLYPH_H     8
#define FONT_SCALE  2   // 1 = 8x8 pixels, 2 = 16x16 pixels (crisp at 1024x768)

#define CHAR_W      (GLYPH_W * FONT_SCALE)
#define CHAR_H      (GLYPH_H * FONT_SCALE)

static volatile uint8_t* fb_addr = 0;
static uint32_t fb_width  = 0;
static uint32_t fb_height = 0;
static uint32_t fb_pitch  = 0;
static uint8_t  fb_bpp    = 32;

static uint32_t cursor_x = 0;
static uint32_t cursor_y = 0;
static uint32_t fg_color = 0x00AAAAAA; // Classic VGA light gray
static uint32_t bg_color = 0x00000000; // Black

// Classic 16-color VGA palette mapped to 32-bit 0x00RRGGBB
static const uint32_t vga_palette[16] = {
    0x000000, 0x0000AA, 0x00AA00, 0x00AAAA,
    0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
    0x555555, 0x5555FF, 0x55FF55, 0x55FFFF,
    0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF
};

void fb_put_pixel(uint32_t x, uint32_t y, uint32_t color) {
    if (!fb_addr || x >= fb_width || y >= fb_height) return;
    volatile uint32_t* pixel = (volatile uint32_t*)(fb_addr + (y * fb_pitch) + (x * (fb_bpp / 8)));
    *pixel = color;
}

void fb_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color) {
    if (!fb_addr) return;
    if (x >= fb_width || y >= fb_height) return;
    if (x + w > fb_width)  w = fb_width - x;
    if (y + h > fb_height) h = fb_height - y;

    uint32_t bytes_per_pixel = fb_bpp / 8;
    for (uint32_t row = 0; row < h; row++) {
        volatile uint32_t* line = (volatile uint32_t*)(fb_addr + ((y + row) * fb_pitch) + (x * bytes_per_pixel));
        for (uint32_t col = 0; col < w; col++) {
            line[col] = color;
        }
    }
}

static void draw_cursor_bar(uint32_t color) {
    // Draw a 2-pixel tall underline bar at the bottom of the active character cell
    fb_fill_rect(cursor_x, cursor_y + CHAR_H - 2, CHAR_W, 2, color);
}

static void fb_draw_glyph(char c, uint32_t px, uint32_t py) {
    uint8_t idx = (uint8_t)c;
    const uint8_t* glyph = (idx >= 0x20 && idx <= 0x7E)
    ? font8x8_ascii[idx - 0x20]
    : font8x8_ascii[0]; // Fallback to space

    for (uint32_t row = 0; row < GLYPH_H; row++) {
        uint8_t bits = glyph[row];
        for (uint32_t col = 0; col < GLYPH_W; col++) {
            uint32_t color = (bits & (1u << col)) ? fg_color : bg_color;
            if (FONT_SCALE == 1) {
                fb_put_pixel(px + col, py + row, color);
            } else {
                fb_fill_rect(px + (col * FONT_SCALE), py + (row * FONT_SCALE),
                             FONT_SCALE, FONT_SCALE, color);
            }
        }
    }
}

static void fb_scroll(void) {
    uint32_t row_bytes  = CHAR_H * fb_pitch;
    uint32_t copy_dwords = ((fb_height - CHAR_H) * fb_pitch) / 4;

    volatile uint32_t* dst = (volatile uint32_t*)fb_addr;
    volatile uint32_t* src = (volatile uint32_t*)(fb_addr + row_bytes);

    for (uint32_t i = 0; i < copy_dwords; i++) {
        dst[i] = src[i];
    }

    // Clear the newly exposed bottom text line
    fb_fill_rect(0, fb_height - CHAR_H, fb_width, CHAR_H, bg_color);
    cursor_y -= CHAR_H;
}

void fb_init(uint32_t addr, uint32_t width, uint32_t height, uint32_t pitch, uint8_t bpp) {
    fb_addr   = (volatile uint8_t*)addr;
    fb_width  = width;
    fb_height = height;
    fb_pitch  = pitch;
    fb_bpp    = bpp;
    kclear();
}

void kset_color(unsigned char color) {
    fg_color = vga_palette[color & 0x0F];
    bg_color = vga_palette[(color >> 4) & 0x0F];
}

static void put_char_internal(char c) {
    if (!fb_addr) return;

    if (c == '\n') {
        cursor_x = 0;
        cursor_y += CHAR_H;
    } else if (c == '\r') {
        cursor_x = 0;
    } else if (c == '\t') {
        uint32_t tab_w = CHAR_W * 4;
        cursor_x = (cursor_x + tab_w) & ~(tab_w - 1);
        if (cursor_x + CHAR_W > fb_width) {
            cursor_x = 0;
            cursor_y += CHAR_H;
        }
    } else if (c == '\b') {
        if (cursor_x >= CHAR_W) {
            cursor_x -= CHAR_W;
            fb_fill_rect(cursor_x, cursor_y, CHAR_W, CHAR_H, bg_color);
        }
    } else {
        fb_draw_glyph(c, cursor_x, cursor_y);
        cursor_x += CHAR_W;
        if (cursor_x + CHAR_W > fb_width) {
            cursor_x = 0;
            cursor_y += CHAR_H;
        }
    }

    if (cursor_y + CHAR_H > fb_height) {
        fb_scroll();
    }
}

void put_char(char c) {
    if (!fb_addr) return;
    draw_cursor_bar(bg_color); // Erase old cursor
    put_char_internal(c);
    draw_cursor_bar(fg_color); // Draw new cursor
}

void kprint(const char* str) {
    if (!fb_addr || !str) return;
    draw_cursor_bar(bg_color);
    for (size_t i = 0; str[i] != '\0'; i++) {
        put_char_internal(str[i]);
    }
    draw_cursor_bar(fg_color);
}

void kclear(void) {
    if (!fb_addr) return;
    fb_fill_rect(0, 0, fb_width, fb_height, bg_color);
    cursor_x = 0;
    cursor_y = 0;
    draw_cursor_bar(fg_color);
}

void kprint_int(int n) {
    if (n == 0) {
        kprint("0");
        return;
    }
    char buf[12];
    int i = 10;
    buf[11] = '\0';

    unsigned int num = (n < 0) ? -(unsigned int)n : (unsigned int)n;
    if (n < 0) {
        put_char('-');
    }
    while (num > 0) {
        buf[i--] = (num % 10) + '0';
        num /= 10;
    }
    kprint(&buf[i + 1]);
}

void fb_draw_text_at(const char* str, uint32_t x, uint32_t y, uint32_t fg, uint32_t bg) {
    if (!fb_addr || !str) return;
    uint32_t saved_fg = fg_color;
    uint32_t saved_bg = bg_color;
    fg_color = fg;
    bg_color = bg;

    uint32_t cx = x;
    uint32_t cy = y;
    for (size_t i = 0; str[i] != '\0'; i++) {
        if (str[i] == '\n') {
            cx = x;
            cy += CHAR_H;
        } else {
            fb_draw_glyph(str[i], cx, cy);
            cx += CHAR_W;
        }
    }
    fg_color = saved_fg;
    bg_color = saved_bg;
}

void fb_blit(const uint32_t* src, uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    if (!fb_addr || !src || x >= fb_width || y >= fb_height) return;

    uint32_t copy_w = (x + w > fb_width)  ? (fb_width - x)  : w;
    uint32_t copy_h = (y + h > fb_height) ? (fb_height - y) : h;

    for (uint32_t row = 0; row < copy_h; row++) {
        volatile uint32_t* dst_line = (volatile uint32_t*)(fb_addr + ((y + row) * fb_pitch) + (x * 4));
        const uint32_t* src_line = src + (row * w);
        for (uint32_t col = 0; col < copy_w; col++) {
            dst_line[col] = src_line[col];
        }
    }
}

void fb_get_info(uint32_t* out_w, uint32_t* out_h) {
    if (out_w) *out_w = fb_width;
    if (out_h) *out_h = fb_height;
}

void kprint_hex8(unsigned char val) {
    const char hex_chars[] = "0123456789ABCDEF";
    char out[3];
    out[0] = hex_chars[(val >> 4) & 0x0F];
    out[1] = hex_chars[val & 0x0F];
    out[2] = '\0';
    kprint(out);
}
