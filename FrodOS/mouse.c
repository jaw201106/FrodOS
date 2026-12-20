#include "mouse.h"
#include "io.h"

#define PS2_DATA_PORT   0x60
#define PS2_STATUS_PORT 0x64
#define PS2_CMD_PORT    0x64

static int32_t mouse_x = 0;
static int32_t mouse_y = 0;
static int32_t max_x   = 1024;
static int32_t max_y   = 768;
static uint8_t mouse_buttons = 0;

static uint8_t packet_cycle = 0;
static uint8_t packet_bytes[3];

static void mouse_wait(uint8_t type) {
    uint32_t timeout = 100000;
    if (type == 0) {
        // Wait until bit 0 (output buffer full) is set
        while (timeout--) {
            if ((inb(PS2_STATUS_PORT) & 1) == 1) return;
        }
    } else {
        // Wait until bit 1 (input buffer empty) is clear
        while (timeout--) {
            if ((inb(PS2_STATUS_PORT) & 2) == 0) return;
        }
    }
}

static void mouse_write(uint8_t data) {
    mouse_wait(1);
    outb(PS2_CMD_PORT, 0xD4); // Tell controller next byte goes to mouse
    mouse_wait(1);
    outb(PS2_DATA_PORT, data);
}

static uint8_t mouse_read(void) {
    mouse_wait(0);
    return inb(PS2_DATA_PORT);
}

void mouse_init(uint32_t screen_w, uint32_t screen_h) {
    max_x   = (int32_t)screen_w;
    max_y   = (int32_t)screen_h;
    mouse_x = max_x / 2;
    mouse_y = max_y / 2;

    // 1. Enable auxiliary PS/2 device
    mouse_wait(1);
    outb(PS2_CMD_PORT, 0xA8);

    // 2. Enable IRQ12 in controller command byte
    mouse_wait(1);
    outb(PS2_CMD_PORT, 0x20);
    mouse_wait(0);
    uint8_t status = (inb(PS2_DATA_PORT) | 2) & ~0x20; // Set bit 1 (IRQ12), clear bit 5 (mouse clock disable)
    mouse_wait(1);
    outb(PS2_CMD_PORT, 0x60);
    mouse_wait(1);
    outb(PS2_DATA_PORT, status);

    // 3. Reset to defaults & enable packet streaming
    mouse_write(0xF6);
    mouse_read(); // ACK (0xFA)
    mouse_write(0xF4);
    mouse_read(); // ACK (0xFA)
}

void mouse_handler_main(void) {
    uint8_t status = inb(PS2_STATUS_PORT);
    // Bit 5 confirms the byte came from the PS/2 mouse, not keyboard
    if (!(status & 0x01) || !(status & 0x20)) {
        return;
    }

    uint8_t data = inb(PS2_DATA_PORT);

    if (packet_cycle == 0) {
        // Bit 3 is always 1 in a valid first packet byte; helps stay synced
        if (!(data & 0x08)) return;
        packet_bytes[0] = data;
        packet_cycle = 1;
    } else if (packet_cycle == 1) {
        packet_bytes[1] = data;
        packet_cycle = 2;
    } else {
        packet_bytes[2] = data;
        packet_cycle = 0;

        // Ignore overflow packets
        if ((packet_bytes[0] & 0x40) || (packet_bytes[0] & 0x80)) return;

        mouse_buttons = packet_bytes[0] & 0x07;

        int32_t dx = (int32_t)packet_bytes[1];
        int32_t dy = (int32_t)packet_bytes[2];
        if (packet_bytes[0] & 0x10) dx |= 0xFFFFFF00; // Sign-extend X
        if (packet_bytes[0] & 0x20) dy |= 0xFFFFFF00; // Sign-extend Y

        mouse_x += dx;
        mouse_y -= dy; // PS/2 Y-axis is inverted relative to screen coordinates

        if (mouse_x < 0) mouse_x = 0;
        if (mouse_y < 0) mouse_y = 0;
        if (mouse_x >= max_x) mouse_x = max_x - 1;
        if (mouse_y >= max_y) mouse_y = max_y - 1;
    }
}

void mouse_get_state(mouse_state_t* out) {
    if (!out) return;
    out->x       = mouse_x;
    out->y       = mouse_y;
    out->buttons = mouse_buttons;
}
