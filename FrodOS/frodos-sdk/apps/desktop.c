// apps/desktop.c
#include "libfrodos.h"

static int hit(int px, int py, int x, int y, int w, int h) {
    return px >= x && px <= x + w && py >= y && py <= y + h;
}

static void box(int x, int y, int w, int h, uint32_t bg, int sink) {
    sys_fill_rect(x, y, w, h, bg);
    uint32_t tl = sink ? 0x404040 : 0xFFFFFF;
    uint32_t br = sink ? 0xFFFFFF : 0x404040;
    sys_fill_rect(x, y, w, 2, tl);
    sys_fill_rect(x, y, 2, h, tl);
    sys_fill_rect(x, y + h - 2, w, 2, br);
    sys_fill_rect(x + w - 2, y, 2, h, br);
}

static int parse_files(char* raw, char names[16][32]) {
    int count = 0, pos = 0;
    for (int i = 0; raw[i] != '\0' && count < 16; i++) {
        if (raw[i] == '\n') {
            names[count][pos] = '\0';
            if (pos > 0) count++;
            pos = 0;
        } else if (pos < 31) {
            names[count][pos++] = raw[i];
        }
    }
    return count;
}

void main(void) {
    uint32_t W = 1024, H = 768;
    sys_get_screen(&W, &H);

    // Big, spacious window dimensions for 1024x768
    int app = 1, wx = 180, wy = 60, ww = 660, wh = 500;
    int drag = 0, dx = 0, dy = 0, prev_l = 0, start = 0, dirty = 1;
    mouse_state_t m = { (int32_t)(W / 2), (int32_t)(H / 2), 0 };
    int ox = m.x, oy = m.y;

    char raw_list[512];
    char files[16][32];
    int file_count = 0;
    int selected = 0;
    int note_num = 1;
    char status_msg[48] = "Select a file and click Run or View";
    char preview_buf[256];
    int viewing = 0;

    sys_list_files(raw_list, sizeof(raw_list));
    file_count = parse_files(raw_list, files);

    const char* names[4] = {"Files", "Synth", "Info", "Exit"};
    uint32_t icols[3] = {0xE6B800, 0xFFFFFF, 0x0000AA};
    unsigned int freqs[7] = {262, 294, 330, 349, 392, 440, 494};

    sys_clear();

    while (1) {
        sys_get_mouse(&m);
        if (m.x < 0) m.x = 0;
        if (m.y < 0) m.y = 0;
        if (m.x > (int32_t)W - 8) m.x = W - 8;
        if (m.y > (int32_t)H - 8) m.y = H - 8;

        int left = (m.buttons & 1);
        int click = left && !prev_l;
        int moved = (m.x != ox || m.y != oy);

        char k = sys_read_char();
        if (k == 'q') { sys_nosound(); sys_clear(); sys_exit(); }
        if (k >= '1' && k <= '3') { app = k - '0'; viewing = 0; dirty = 1; }
        if (k == 'x') { app = 0; sys_nosound(); dirty = 1; }

        if (click) {
            dirty = 1;
            // Start Button & Menu
            if (hit(m.x, m.y, 6, H - 30, 100, 24)) start = !start;
            else if (start) {
                for (int i = 0; i < 4; i++) {
                    if (hit(m.x, m.y, 6, H - 142 + i * 28, 130, 26)) {
                        if (i == 3) { sys_nosound(); sys_clear(); sys_exit(); }
                        app = i + 1; viewing = 0;
                    }
                }
                start = 0;
            } else {
                // Desktop Icons
                for (int i = 0; i < 3; i++) {
                    if (hit(m.x, m.y, 24, 24 + i * 95, 56, 56)) {
                        app = i + 1; viewing = 0;
                    }
                }
            }

            // Window Controls & App Actions
            if (app) {
                if (hit(m.x, m.y, wx + ww - 28, wy + 6, 22, 22)) {
                    app = 0; sys_nosound();
                } else if (hit(m.x, m.y, wx + 4, wy + 4, ww - 36, 26)) {
                    drag = 1; dx = m.x - wx; dy = m.y - wy;
                } else if (app == 1) {
                    int cx = wx + 16, cy = wy + 42;

                    // Wide Toolbar Buttons: [Run] [View] [+New] [Refresh]
                    if (hit(m.x, m.y, cx, cy, 80, 28) && file_count > 0) {
                        int res = sys_exec(files[selected]);
                        if (res < 0) {
                            const char* err = "Not an executable file!";
                            int j = 0; while (err[j]) { status_msg[j] = err[j]; j++; }
                            status_msg[j] = '\0';
                        }
                    } else if (hit(m.x, m.y, cx + 92, cy, 95, 28) && file_count > 0) {
                        uint32_t out_sz = 0;
                        for (int j = 0; j < 256; j++) preview_buf[j] = 0;
                        if (sys_read_file(files[selected], preview_buf, 240, &out_sz) == 0) {
                            for (uint32_t j = 0; j < out_sz; j++) {
                                if (preview_buf[j] < 32 || preview_buf[j] > 126) preview_buf[j] = '.';
                            }
                            preview_buf[out_sz] = '\0';
                            viewing = !viewing;
                        }
                    } else if (hit(m.x, m.y, cx + 199, cy, 95, 28)) {
                        char fname[16] = "note_0";
                        fname[5] = '0' + (note_num++ % 10);
                        sys_create_file(fname);
                        const char* msg = "Welcome to FrodOS!";
                        sys_write_file(fname, msg, 26);

                        sys_list_files(raw_list, sizeof(raw_list));
                        file_count = parse_files(raw_list, files);
                        selected = file_count - 1;
                        viewing = 0;
                    } else if (hit(m.x, m.y, cx + 306, cy, 135, 28)) {
                        sys_list_files(raw_list, sizeof(raw_list));
                        file_count = parse_files(raw_list, files);
                        viewing = 0;
                    }

                    // File List Rows
                    int list_y = cy + 38;
                    for (int i = 0; i < file_count && i < 14; i++) {
                        if (hit(m.x, m.y, cx + 4, list_y + 4 + i * 24, ww - 40, 22)) {
                            selected = i;
                            viewing = 0;
                        }
                    }
                }
            }
        }

        if (!left && drag) { drag = 0; dirty = 1; }
        if (drag && moved) { wx = m.x - dx; wy = m.y - dy; dirty = 1; }

        if (dirty || moved) {
            if (dirty) {
                sys_fill_rect(0, 0, W, H - 36, 0x008080);
                for (int i = 0; i < 3; i++) {
                    box(24, 24 + i * 95, 56, 56, icols[i], 0);
                    sys_draw_text(names[i], 16, 86 + i * 95, 0xFFFFFF, 0x008080);
                }
            } else {
                sys_fill_rect(ox, oy, 8, 8, 0x008080);
                if (ox < 130 && oy < 330) {
                    for (int i = 0; i < 3; i++) {
                        box(24, 24 + i * 95, 56, 56, icols[i], 0);
                        sys_draw_text(names[i], 16, 86 + i * 95, 0xFFFFFF, 0x008080);
                    }
                }
            }

            if (app) {
                box(wx, wy, ww, wh, 0xC0C0C0, 0);
                sys_fill_rect(wx + 4, wy + 4, ww - 8, 26, 0x000080);
                sys_draw_text(names[app - 1], wx + 12, wy + 9, 0xFFFFFF, 0x000080);
                box(wx + ww - 28, wy + 6, 22, 22, 0xAA0000, 0);
                sys_draw_text("X", wx + ww - 25, wy + 9, 0xFFFFFF, 0xAA0000);

                int cx = wx + 16, cy = wy + 42;
                if (app == 1) {
                    // Wide Action Buttons
                    box(cx, cy, 80, 28, 0xC0C0C0, 0);
                    sys_draw_text("Run", cx + 16, cy + 6, 0x006600, 0xC0C0C0);

                    box(cx + 92, cy, 95, 28, 0xC0C0C0, viewing);
                    sys_draw_text("View", cx + 108, cy + 6, 0, 0xC0C0C0);

                    box(cx + 199, cy, 95, 28, 0xC0C0C0, 0);
                    sys_draw_text("New", cx + 214, cy + 6, 0x0000AA, 0xC0C0C0);

                    box(cx + 306, cy, 135, 28, 0xC0C0C0, 0);
                    sys_draw_text("Refresh", cx + 318, cy + 6, 0, 0xC0C0C0);

                    // Big File List / Viewer Area
                    int list_y = cy + 38;
                    int list_h = wh - 115;
                    box(cx, list_y, ww - 32, list_h, 0xFFFFFF, 1);

                    if (viewing && file_count > 0) {
                        sys_draw_text("Preview (click View to close):", cx + 10, list_y + 10, 0x000080, 0xFFFFFF);
                        char line[40];
                        for (int r = 0; r < 6; r++) {
                            int start_idx = r * 36;
                            int k_idx = 0;
                            while (k_idx < 36 && preview_buf[start_idx + k_idx] != '\0') {
                                line[k_idx] = preview_buf[start_idx + k_idx];
                                k_idx++;
                            }
                            line[k_idx] = '\0';
                            if (k_idx > 0) sys_draw_text(line, cx + 10, list_y + 38 + r * 22, 0, 0xFFFFFF);
                        }
                    } else {
                        for (int i = 0; i < file_count && i < 14; i++) {
                            int ry = list_y + 6 + i * 24;
                            if (i == selected) {
                                sys_fill_rect(cx + 4, ry, ww - 40, 22, 0x000080);
                                sys_draw_text(files[i], cx + 12, ry + 3, 0xFFFFFF, 0x000080);
                            } else {
                                sys_draw_text(files[i], cx + 12, ry + 3, 0, 0xFFFFFF);
                            }
                        }
                    }

                    sys_draw_text(status_msg, cx, wy + wh - 26, 0x303030, 0xC0C0C0);
                } else if (app == 2) {
                    for (int i = 0; i < 7; i++) {
                        int kx = cx + i * 88;
                        int p = left && hit(m.x, m.y, kx, cy + 16, 80, 360);
                        box(kx, cy + 16, 80, 360, p ? 0xFFFF00 : 0xFFFFFF, p);
                    }
                } else if (app == 3) {
                    sys_draw_text("Welcome to FrodOS 0.12!", cx, cy + 16, 0, 0xC0C0C0);
                    sys_draw_text("Click around! There is plenty to do!", cx, cy + 48, 0, 0xC0C0C0);
                    sys_draw_text("Keys: [1]Files [2]Synth [3]Info [Q]Quit", cx, cy + 80, 0, 0xC0C0C0);
                }
            }

            // Bigger Taskbar & Start Menu
            box(0, H - 36, W, 36, 0xC0C0C0, 0);
            box(6, H - 30, 100, 24, 0xC0C0C0, start);
            sys_draw_text("Start", 16, H - 26, 0, 0xC0C0C0);
            if (start) {
                box(6, H - 148, 130, 114, 0xC0C0C0, 0);
                for (int i = 0; i < 4; i++) {
                    sys_draw_text(names[i], 18, H - 140 + i * 28, i == 3 ? 0xAA0000 : 0, 0xC0C0C0);
                }
            }

            // 8x8 Cursor
            sys_fill_rect(m.x, m.y, 8, 8, 0xFFFFFF);
            sys_fill_rect(m.x + 1, m.y + 1, 6, 6, 0);
            dirty = 0;
        }

        // Synth Audio Handling (scaled to big piano keys)
        if (app == 2) {
            int cx = wx + 16, cy = wy + 42, play = 0;
            for (int i = 0; i < 7; i++) {
                if (left && hit(m.x, m.y, cx + i * 88, cy + 16, 80, 360)) {
                    sys_play_sound(freqs[i]); play = 1;
                }
            }
            if (!play) sys_nosound();
        }

        ox = m.x; oy = m.y; prev_l = left;
        sys_yield();
    }
}
