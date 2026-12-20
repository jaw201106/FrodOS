#ifndef MOUSE_H
#define MOUSE_H

#include <stdint.h>

typedef struct {
    int32_t  x;
    int32_t  y;
    uint8_t  buttons; // Bit 0 = Left, Bit 1 = Right, Bit 2 = Middle
} __attribute__((packed)) mouse_state_t;

void mouse_init(uint32_t screen_w, uint32_t screen_h);
void mouse_handler_main(void);
void mouse_get_state(mouse_state_t* out);

#endif
