/* PS/2 keyboard — IRQ1, port 0x60. Scan code set 1 make codes → ASCII. */
#include "drivers/keyboard.h"
#include "drivers/vga.h"
#include "kernel/pic.h"
#include <stdint.h>

#define KBD_DATA 0x60

static inline uint8_t inb(uint16_t port)
{
    uint8_t v;
    __asm__ volatile("inb %%dx, %b0" : "=a"(v) : "d"(port) : "memory");
    return v;
}

/* Set 1 make codes → lowercase / digits / space / enter. 0 = ignore */
static const char scancode_ascii[128] = {
    [0x01] = 0,   /* esc */
    [0x02] = '1', [0x03] = '2', [0x04] = '3', [0x05] = '4',
    [0x06] = '5', [0x07] = '6', [0x08] = '7', [0x09] = '8',
    [0x0A] = '9', [0x0B] = '0',
    [0x0E] = 0,   /* backspace */
    [0x0F] = '\t',
    [0x10] = 'q', [0x11] = 'w', [0x12] = 'e', [0x13] = 'r',
    [0x14] = 't', [0x15] = 'y', [0x16] = 'u', [0x17] = 'i',
    [0x18] = 'o', [0x19] = 'p',
    [0x1C] = '\n',
    [0x1E] = 'a', [0x1F] = 's', [0x20] = 'd', [0x21] = 'f',
    [0x22] = 'g', [0x23] = 'h', [0x24] = 'j', [0x25] = 'k',
    [0x26] = 'l',
    [0x2C] = 'z', [0x2D] = 'x', [0x2E] = 'c', [0x2F] = 'v',
    [0x30] = 'b', [0x31] = 'n', [0x32] = 'm',
    [0x39] = ' ',
};

void keyboard_handler(void)
{
    uint8_t sc = inb(KBD_DATA);
    if (sc >= 0x80)
        return;
    if (sc == 0xE0)
        return;
    if (sc >= sizeof(scancode_ascii) / sizeof(scancode_ascii[0]))
        return;
    {
        char c = scancode_ascii[sc];
        if (c)
            vga_putchar((unsigned char)c);
    }
}

void keyboard_init(void)
{
    pic_unmask_irq(1);
}
