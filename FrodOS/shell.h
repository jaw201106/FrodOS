#ifndef SHELL_H
#define SHELL_H

// Core Safe freestanding types definition layer
typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int   uint32_t;

typedef struct {
    uint32_t x, y, w, h, color;
} __attribute__((packed)) sys_rect_t;

typedef struct {
    const char* str;
    uint32_t x, y, fg, bg;
} __attribute__((packed)) sys_text_t;

typedef struct {
    const uint32_t* pixels;
    uint32_t x, y, w, h;
} __attribute__((packed)) sys_blit_t;

// --- Video / Screen Console Functions ---
void kclear(void);
void kprint(const char* str);
void kprint_int(int n);
void put_char(char c);
void kset_color(unsigned char color);
void update_cursor(void);
void fb_init(uint32_t addr, uint32_t width, uint32_t height, uint32_t pitch, uint8_t bpp);
void fb_put_pixel(uint32_t x, uint32_t y, uint32_t color);
void fb_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
void fb_init(uint32_t addr, uint32_t width, uint32_t height, uint32_t pitch, uint8_t bpp);
void fb_put_pixel(uint32_t x, uint32_t y, uint32_t color);
void fb_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
void fb_draw_text_at(const char* str, uint32_t x, uint32_t y, uint32_t fg, uint32_t bg);
void fb_blit(const uint32_t* src, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
void fb_get_info(uint32_t* out_w, uint32_t* out_h);

// --- Core OS / Shell Flow Control ---
void launch_shell(void* mboot_ptr);
void process_command(char* buffer, void* mboot_ptr);
int str_compare(char* s1, char* s2);
int str_compare_partial(char* s1, char* s2);

// --- IDT & Interrupt Functions ---
void idt_install(void);

void kprint_hex8(uint8_t val);

#endif
