// apps/libfrodos.h
#ifndef LIBFRODOS_H
#define LIBFRODOS_H

typedef unsigned int uint32_t;
typedef int int32_t;
typedef unsigned char uint8_t;
typedef __SIZE_TYPE__ size_t;

typedef struct {
    uint32_t x, y, w, h, color;
} sys_rect_t;

typedef struct {
    const char* str;
    uint32_t x, y, fg, bg;
} sys_text_t;

typedef struct {
    const uint32_t* pixels;
    uint32_t x, y, w, h;
} sys_blit_t;

typedef struct {
    int32_t x;
    int32_t y;
    uint8_t buttons; // Bit 0 = Left, Bit 1 = Right, Bit 2 = Middle
} __attribute__((packed)) mouse_state_t;

int make_syscall(int num, unsigned int arg1);
void sys_print(const char* s);
void sys_yield(void);
char sys_read_char(void);
void sys_clear(void);
void sys_delay(int loops);
void sys_exit(void);
void sys_play_sound(unsigned int freq);
void sys_nosound(void);
int user_strcmp(const char* a, const char* b);

static inline void sys_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color) {
    sys_rect_t r = { x, y, w, h, color };
    uint32_t eax = 30;
    __asm__ volatile ("int $0x80" : "+a"(eax) : "b"(&r) : "memory");
}

static inline void sys_draw_text(const char* str, uint32_t x, uint32_t y, uint32_t fg, uint32_t bg) {
    sys_text_t t = { str, x, y, fg, bg };
    uint32_t eax = 31;
    __asm__ volatile ("int $0x80" : "+a"(eax) : "b"(&t) : "memory");
}

static inline void sys_blit(const uint32_t* pixels, uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    sys_blit_t b = { pixels, x, y, w, h };
    uint32_t eax = 32;
    __asm__ volatile ("int $0x80" : "+a"(eax) : "b"(&b) : "memory");
}

static inline void sys_get_mouse(mouse_state_t* state) {
    uint32_t eax = 33;
    __asm__ volatile ("int $0x80" : "+a"(eax) : "b"(state) : "memory");
}

static inline void sys_get_screen(uint32_t* w, uint32_t* h) {
    uint32_t dims[2] = { 640, 480 };
    uint32_t eax = 34;
    __asm__ volatile ("int $0x80" : "+a"(eax) : "b"(dims) : "memory");
    *w = dims[0];
    *h = dims[1];
}

static inline int sys_create_file(const char* name) {
    return make_syscall(10, (unsigned int)name);
}

static inline int sys_write_file(const char* name, const void* buf, uint32_t size) {
    uint32_t params[3] = { (uint32_t)name, (uint32_t)buf, size };
    return make_syscall(11, (unsigned int)params);
}

static inline int sys_read_file(const char* name, void* buf, uint32_t max_len, uint32_t* out_size) {
    uint32_t params[4] = { (uint32_t)name, (uint32_t)buf, max_len, (uint32_t)out_size };
    return make_syscall(12, (unsigned int)params);
}

static inline int sys_list_files(char* buf, uint32_t max_len) {
    uint32_t params[2] = { (uint32_t)buf, max_len };
    return make_syscall(13, (unsigned int)params);
}

static inline int sys_exec(const char* app_name) {
    return make_syscall(20, (unsigned int)app_name);
}

#endif
