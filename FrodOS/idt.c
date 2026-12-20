// idt.c
#include "shell.h"
#include "io.h"        // Uses your standard centralized I/O assembly routines

struct idt_entry {
    unsigned short base_low;
    unsigned short sel;
    unsigned char  always0;
    unsigned char  flags;
    unsigned short base_high;
} __attribute__((packed));

struct idt_ptr {
    unsigned short limit;
    unsigned int   base;
} __attribute__((packed));

// Global instances
struct idt_entry idt[256];
struct idt_ptr idtp;

// Declarations for external assembly functions mapped inside boot.s / user_jump.s
extern void idt_load(void);
extern void exception13_handler(void); // General Protection Fault (Vector 13)
extern void irq0_handler(void);        // System Timer Clock Ticker (Vector 32)
extern void irq1_handler(void);        // System Keyboard Driver    (Vector 33)
extern void irq12_handler(void);       // PS/2 Mouse Driver         (Vector 44)
extern void syscall_asm_handler(void); // Assembly handler for INT 0x80 Syscalls
extern void exception14_handler(void);

void idt_set_gate(unsigned char num, unsigned long base, unsigned short sel, unsigned char flags) {
    idt[num].base_low = (base & 0xFFFF);
    idt[num].base_high = (base >> 16) & 0xFFFF;
    idt[num].sel = sel;
    idt[num].always0 = 0;
    idt[num].flags = flags;
}

void idt_install(void) {
    idtp.limit = (sizeof(struct idt_entry) * 256) - 1;
    idtp.base = (unsigned int)&idt;

    // 1. Clear the IDT out thoroughly to catch any dead loops
    for(int i = 0; i < 256; i++) {
        idt_set_gate(i, 0, 0, 0);
    }

    // 2. Standard PIC Cascading Initialization Remap Engine
    outb(0x20, 0x11); outb(0xA0, 0x11);
    outb(0x21, 0x20); outb(0xA1, 0x28);
    outb(0x21, 0x04); outb(0xA1, 0x02);
    outb(0x21, 0x01); outb(0xA1, 0x01);

    // 3. Robust PIC Mask Adjustment: Enable Timer (Bit 0), Keyboard (Bit 1), and Cascade IRQ2 (Bit 2)
    // Binary: 11111000 -> Hex: 0xF8
    outb(0x21, 0xF8);
    // Enable IRQ12 (Bit 4 on Slave PIC -> 11101111 = 0xEF)
    outb(0xA1, 0xEF);

    // 4. Register CPU Core Fault Trap Exception Barriers
    idt_set_gate(13, (unsigned int)exception13_handler, 0x08, 0x8E);
    idt_set_gate(14, (unsigned int)exception14_handler, 0x08, 0x8E);

    // 5. Register Asynchronous Hardware Intercept Vectors
    idt_set_gate(32, (unsigned int)irq0_handler, 0x08, 0x8E);  // Vector 32 = PIT Timer (IRQ 0)
    idt_set_gate(33, (unsigned int)irq1_handler, 0x08, 0x8E);  // Vector 33 = Keyboard  (IRQ 1)
    idt_set_gate(44, (unsigned int)irq12_handler, 0x08, 0x8E); // Vector 44 = Mouse     (IRQ 12)

    // 6. Register the Software Interrupt System Call Gate (Vector 0x80)
    // 0xEE sets Privilege Level 3, allowing Ring 3 software to call this gate.
    idt_set_gate(0x80, (unsigned int)syscall_asm_handler, 0x08, 0xEE);

    // 7. Safely load the IDT CPU register barrier boundaries
    idt_load();
}
