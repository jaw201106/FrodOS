#include "libfrodos.h"

// 160x120 logical canvas rendered at 4x scale = 640x480 on screen
#define LOG_W 160
#define LOG_H 120
#define SCALE 4

// 4 bits per pixel = 9,600 bytes in .data (safe for FXE loader)
static uint8_t canvas[(LOG_W * LOG_H) / 2] = { 0x11 };

// 12x12 Arrow Cursor Bitmap (0 = transparent, 1 = black outline, 2 = white fill)
static const uint8_t cursor_bmp[12][12] = {
    {1,0,0,0,0,0,0,0,0,0,0,0},
    {1,1,0,0,0,0,0,0,0,0,0,0},
    {1,2,1,0,0,0,0,0,0,0,0,0},
    {1,2,2,1,0,0,0,0,0,0,0,0},
    {1,2,2,2,1,0,0,0,0,0,0,0},
    {1,2,2,2,2,1,0,0,0,0,0,0},
    {1,2,2,2,2,2,1,0,0,0,0,0},
    {1,2,2,2,1,1,1,1,0,0,0,0},
    {1,2,1,2,1,0,0,0,0,0,0,0},
    {1,1,0,1,2,1,0,0,0,0,0,0},
    {0,0,0,1,2,1,0,0,0,0,0,0},
    {0,0,0,0,1,1,0,0,0,0,0,0}
};

// Palette colors
#define COL_BLACK   0x000000
#define COL_WHITE   0xFFFFFF
#define COL_RED     0xFF3B30
#define COL_GREEN   0x34C759
#define COL_BLUE    0x007AFF
#define COL_YELLOW  0xFFCC00
#define COL_PURPLE  0xAF52DE
#define COL_ORANGE  0xFF9500
#define COL_GRAY    0x8E8E93
#define COL_DARK    0x2C2C2E
#define COL_BG      0x1C1C1E

static const uint32_t palette[8] = {
    COL_BLACK, COL_WHITE, COL_RED, COL_GREEN,
    COL_BLUE, COL_YELLOW, COL_PURPLE, COL_ORANGE
};
#define NUM_COLORS 8

static uint32_t scr_w = 1024;
static uint32_t scr_h = 768;
static int canvas_x = 192;
static int canvas_y = 144;

static uint32_t cursor_patch[12 * 12] = { 0 };

static inline void set_pixel(int lx, int ly, uint8_t col_idx) {
    if (lx < 0 || lx >= LOG_W || ly < 0 || ly >= LOG_H) return;
    int idx = ly * LOG_W + lx;
    int byte_idx = idx >> 1;
    if (idx & 1) {
        canvas[byte_idx] = (canvas[byte_idx] & 0x0F) | ((col_idx & 0x0F) << 4);
    } else {
        canvas[byte_idx] = (canvas[byte_idx] & 0xF0) | (col_idx & 0x0F);
    }
}

static inline uint8_t get_pixel(int lx, int ly) {
    int idx = ly * LOG_W + lx;
    uint8_t b = canvas[idx >> 1];
    return (idx & 1) ? (b >> 4) : (b & 0x0F);
}

// Compute the exact pixel color of the top toolbar at (sx, sy)
uint32_t get_toolbar_pixel(int sx, int sy, uint8_t current_idx, int brush_size) {
    // Color swatches
    for (int i = 0; i < NUM_COLORS; i++) {
        int bx = 10 + (i * 34);
        int by = 8;
        if (sx >= bx && sx < bx + 24 && sy >= by && sy < by + 24) {
            return palette[i];
        }
        if (i == current_idx && sx >= bx - 2 && sx < bx + 26 && sy >= by - 2 && sy < by + 26) {
            return COL_YELLOW;
        }
    }

    // Size buttons (S, M, L) & Clear / Exit buttons
    if (sy >= 8 && sy < 32) {
        if (sx >= 370 && sx < 394) return (brush_size == 0) ? COL_BLUE : COL_GRAY;
        if (sx >= 400 && sx < 424) return (brush_size == 1) ? COL_BLUE : COL_GRAY;
        if (sx >= 430 && sx < 454) return (brush_size == 3) ? COL_BLUE : COL_GRAY;
        if (sx >= 480 && sx < 540) return COL_RED;
        int exit_x = (int)scr_w - 75;
        if (sx >= exit_x && sx < exit_x + 60) return COL_GRAY;
    }

    return COL_DARK;
}

uint32_t get_screen_bg(int sx, int sy, uint8_t current_idx, int brush_size) {
    int cx = sx - canvas_x;
    int cy = sy - canvas_y;
    if (cx >= 0 && cx < LOG_W * SCALE && cy >= 0 && cy < LOG_H * SCALE) {
        return palette[get_pixel(cx / SCALE, cy / SCALE)];
    }
    if (sy < 40) {
        return get_toolbar_pixel(sx, sy, current_idx, brush_size);
    }
    return COL_BG;
}

void draw_ui(uint8_t current_idx, int brush_size) {
    sys_fill_rect(0, 0, scr_w, 40, COL_DARK);

    for (int i = 0; i < NUM_COLORS; i++) {
        uint32_t bx = 10 + (i * 34);
        uint32_t by = 8;
        sys_fill_rect(bx - 2, by - 2, 28, 28, (i == current_idx) ? COL_YELLOW : COL_DARK);
        sys_fill_rect(bx, by, 24, 24, palette[i]);
    }

    sys_draw_text("SIZE:", 300, 12, COL_WHITE, COL_DARK);

    // Shifted right to x = 370, 400, 430 for clean spacing after "SIZE:"
    sys_fill_rect(370, 8, 24, 24, brush_size == 0 ? COL_BLUE : COL_GRAY);
    sys_draw_text("S", 378, 12, COL_WHITE, brush_size == 0 ? COL_BLUE : COL_GRAY);

    sys_fill_rect(400, 8, 24, 24, brush_size == 1 ? COL_BLUE : COL_GRAY);
    sys_draw_text("M", 408, 12, COL_WHITE, brush_size == 1 ? COL_BLUE : COL_GRAY);

    sys_fill_rect(430, 8, 24, 24, brush_size == 3 ? COL_BLUE : COL_GRAY);
    sys_draw_text("L", 438, 12, COL_WHITE, brush_size == 3 ? COL_BLUE : COL_GRAY);

    sys_fill_rect(480, 8, 60, 24, COL_RED);
    sys_draw_text("CLEAR", 490, 12, COL_WHITE, COL_RED);

    uint32_t exit_x = scr_w - 75;
    sys_fill_rect(exit_x, 8, 60, 24, COL_GRAY);
    sys_draw_text("EXIT", exit_x + 14, 12, COL_WHITE, COL_GRAY);
}

void erase_cursor_at(int mx, int my, uint8_t current_idx, int brush_size) {
    if (mx < 0 || my < 0 || mx + 12 > (int)scr_w || my + 12 > (int)scr_h) return;

    if (my < 40) {
        draw_ui(current_idx, brush_size);
        return;
    }

    for (int dy = 0; dy < 12; dy++) {
        for (int dx = 0; dx < 12; dx++) {
            cursor_patch[dy * 12 + dx] = get_screen_bg(mx + dx, my + dy, current_idx, brush_size);
        }
    }
    sys_blit(cursor_patch, (uint32_t)mx, (uint32_t)my, 12, 12);
}

void draw_cursor_at(int mx, int my, uint8_t current_idx, int brush_size) {
    if (mx < 0 || my < 0 || mx + 12 > (int)scr_w || my + 12 > (int)scr_h) return;
    for (int dy = 0; dy < 12; dy++) {
        for (int dx = 0; dx < 12; dx++) {
            uint8_t px = cursor_bmp[dy][dx];
            if (px == 1)      cursor_patch[dy * 12 + dx] = COL_BLACK;
            else if (px == 2) cursor_patch[dy * 12 + dx] = COL_WHITE;
            else              cursor_patch[dy * 12 + dx] = get_screen_bg(mx + dx, my + dy, current_idx, brush_size);
        }
    }
    sys_blit(cursor_patch, (uint32_t)mx, (uint32_t)my, 12, 12);
}

void draw_brush(int lx, int ly, int radius, uint8_t color_idx) {
    for (int dy = -radius; dy <= radius; dy++) {
        for (int dx = -radius; dx <= radius; dx++) {
            if (dx * dx + dy * dy <= radius * radius) {
                set_pixel(lx + dx, ly + dy, color_idx);
            }
        }
    }

    int x0 = lx - radius; if (x0 < 0) x0 = 0;
    int y0 = ly - radius; if (y0 < 0) y0 = 0;
    int x1 = lx + radius + 1; if (x1 > LOG_W) x1 = LOG_W;
    int y1 = ly + radius + 1; if (y1 > LOG_H) y1 = LOG_H;

    if (x1 > x0 && y1 > y0) {
        sys_fill_rect(
            (uint32_t)(canvas_x + x0 * SCALE),
                      (uint32_t)(canvas_y + y0 * SCALE),
                      (uint32_t)((x1 - x0) * SCALE),
                      (uint32_t)((y1 - y0) * SCALE),
                      palette[color_idx]
        );
    }
}

void draw_line(int x0, int y0, int x1, int y1, int radius, uint8_t color_idx) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;

    while (1) {
        draw_brush(x0, y0, radius, color_idx);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void clear_canvas(void) {
    for (int i = 0; i < (LOG_W * LOG_H) / 2; i++) {
        canvas[i] = 0x11;
    }
    sys_fill_rect((uint32_t)canvas_x, (uint32_t)canvas_y, LOG_W * SCALE, LOG_H * SCALE, COL_WHITE);
}

void main(void) {
    sys_get_screen(&scr_w, &scr_h);
    canvas_x = ((int)scr_w - (LOG_W * SCALE)) / 2;
    canvas_y = ((int)scr_h - (LOG_H * SCALE)) / 2 + 20;

    uint8_t current_idx = 0;
    int brush_size = 1;

    sys_fill_rect(0, 0, scr_w, scr_h, COL_BG);
    clear_canvas();
    draw_ui(current_idx, brush_size);

    mouse_state_t mouse;
    sys_get_mouse(&mouse);

    int cur_mx = mouse.x;
    int cur_my = mouse.y;
    int prev_lx = -1, prev_ly = -1;
    int was_pressed = 0;
    int exit_x = (int)scr_w - 75;

    draw_cursor_at(cur_mx, cur_my, current_idx, brush_size);

    while (1) {
        sys_get_mouse(&mouse);
        int left_click  = (mouse.buttons & 1);
        int right_click = (mouse.buttons & 2);
        int moved = (mouse.x != cur_mx || mouse.y != cur_my);

        if (moved || left_click || right_click) {
            erase_cursor_at(cur_mx, cur_my, current_idx, brush_size);
        }

        // 1. Toolbar Clicks
        if (left_click && !was_pressed && mouse.y < 40) {
            for (int i = 0; i < NUM_COLORS; i++) {
                int bx = 10 + (i * 34);
                if (mouse.x >= bx && mouse.x <= bx + 24 && mouse.y >= 8 && mouse.y <= 32) {
                    current_idx = (uint8_t)i;
                    draw_ui(current_idx, brush_size);
                }
            }
            if (mouse.y >= 8 && mouse.y <= 32) {
                if (mouse.x >= 370 && mouse.x <= 394) { brush_size = 0; draw_ui(current_idx, brush_size); }
                if (mouse.x >= 400 && mouse.x <= 424) { brush_size = 1; draw_ui(current_idx, brush_size); }
                if (mouse.x >= 430 && mouse.x <= 454) { brush_size = 3; draw_ui(current_idx, brush_size); }
                if (mouse.x >= 480 && mouse.x <= 540) { clear_canvas(); }
                if (mouse.x >= exit_x && mouse.x <= exit_x + 60) { break; }
            }
        }

        // 2. Canvas Drawing
        if (left_click || right_click) {
            int cx = mouse.x - canvas_x;
            int cy = mouse.y - canvas_y;
            if (cx >= 0 && cx < LOG_W * SCALE && cy >= 0 && cy < LOG_H * SCALE) {
                int lx = cx / SCALE;
                int ly = cy / SCALE;
                uint8_t col_idx = right_click ? 1 : current_idx;

                if (was_pressed && prev_lx != -1) {
                    draw_line(prev_lx, prev_ly, lx, ly, brush_size, col_idx);
                } else {
                    draw_brush(lx, ly, brush_size, col_idx);
                }
                prev_lx = lx;
                prev_ly = ly;
            } else {
                prev_lx = -1;
                prev_ly = -1;
            }
        } else {
            prev_lx = -1;
            prev_ly = -1;
        }

        cur_mx = mouse.x;
        cur_my = mouse.y;
        if (moved || left_click || right_click) {
            draw_cursor_at(cur_mx, cur_my, current_idx, brush_size);
        }

        was_pressed = (left_click || right_click);
        sys_yield();
    }

    sys_clear();
}
