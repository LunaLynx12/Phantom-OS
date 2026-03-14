#include "kernel/pic.h"

static inline void outb(uint16_t port, uint8_t v)
{
    __asm__ volatile("outb %b0, %%dx" : : "a"(v), "d"(port) : "memory");
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t v;
    __asm__ volatile("inb %%dx, %b0" : "=a"(v) : "d"(port) : "memory");
    return v;
}

static inline void io_wait(void)
{
    outb(0x80, 0);
}

void pic_remap(void)
{
    /* Save masks */
    uint8_t a1 = 0xFF, a2 = 0xFF;

    outb(PIC1_CMD, ICW1_INIT | ICW1_ICW4);
    io_wait();
    outb(PIC2_CMD, ICW1_INIT | ICW1_ICW4);
    io_wait();

    outb(PIC1_DATA, PIC_MASTER_OFFSET);
    io_wait();
    outb(PIC2_DATA, PIC_SLAVE_OFFSET);
    io_wait();

    outb(PIC1_DATA, 4);
    io_wait();
    outb(PIC2_DATA, 2);
    io_wait();

    outb(PIC1_DATA, ICW4_8086);
    io_wait();
    outb(PIC2_DATA, ICW4_8086);
    io_wait();

    outb(PIC1_DATA, a1);
    outb(PIC2_DATA, a2);
    /* Master base 0x20 -> IRQ0..7 -> vectors 32..39 (never 8..15 — #DF is 8). */
}

void pic_mask_all(void)
{
    outb(PIC1_DATA, 0xFF);
    outb(PIC2_DATA, 0xFF);
}

void pic_unmask_irq(uint8_t irq)
{
    uint16_t port = (irq < 8) ? PIC1_DATA : PIC2_DATA;
    uint8_t mask = inb(port);
    mask &= (uint8_t)~(1u << (irq % 8));
    outb(port, mask);
}

void pic_send_eoi(uint8_t irq)
{
    if (irq >= 8)
        outb(PIC2_CMD, 0x20);
    outb(PIC1_CMD, 0x20);
}
