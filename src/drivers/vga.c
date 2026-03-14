/* VGA text mode 80x25 @ 0xB8000 — ring 0, identity map */
#include "drivers/vga.h"

static unsigned s_row;
static unsigned s_col;
static uint8_t s_attr = VGA_DEFAULT_ATTR;

static void vga_scroll_one(void)
{
    unsigned y, x;
    for (y = 1; y < VGA_HEIGHT; y++)
        for (x = 0; x < VGA_WIDTH; x++)
            VGA_MEM[(y - 1) * VGA_WIDTH + x] = VGA_MEM[y * VGA_WIDTH + x];
    {
        uint16_t blank = (uint16_t)s_attr << 8 | (uint16_t)' ';
        for (x = 0; x < VGA_WIDTH; x++)
            VGA_MEM[(VGA_HEIGHT - 1) * VGA_WIDTH + x] = blank;
    }
}

static inline void outb(uint16_t port, uint8_t val)
{
    __asm__ volatile("outb %b0, %%dx" : : "a"(val), "d"(port) : "memory");
}

static void vga_hw_cursor(unsigned row, unsigned col)
{
    uint16_t pos = (uint16_t)(row * VGA_WIDTH + col);
    outb(0x3D4, 14);
    outb(0x3D5, (uint8_t)(pos >> 8));
    outb(0x3D4, 15);
    outb(0x3D5, (uint8_t)(pos & 0xFF));
}

void vga_init(void)
{
    s_row = 0;
    s_col = 0;
    s_attr = VGA_DEFAULT_ATTR;
    vga_hw_cursor(0, 0);
}

void vga_clear(void)
{
    uint16_t cell = (uint16_t)s_attr << 8 | (uint16_t)' ';
    unsigned i;
    for (i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++)
        VGA_MEM[i] = cell;
    s_row = 0;
    s_col = 0;
    vga_hw_cursor(0, 0);
}

void vga_set_attr(uint8_t attr)
{
    s_attr = attr;
}

void vga_move_cursor(unsigned row, unsigned col)
{
    if (row < VGA_HEIGHT)
        s_row = row;
    if (col < VGA_WIDTH)
        s_col = col;
    vga_hw_cursor(s_row, s_col);
}

void vga_get_cursor(unsigned *row, unsigned *col)
{
    if (row)
        *row = s_row;
    if (col)
        *col = s_col;
}

void vga_putchar(unsigned char c)
{
    if (c == '\n') {
        s_col = 0;
        s_row++;
        if (s_row >= VGA_HEIGHT) {
            vga_scroll_one();
            s_row = VGA_HEIGHT - 1;
        }
        vga_hw_cursor(s_row, s_col);
        return;
    }
    if (c == '\r') {
        s_col = 0;
        vga_hw_cursor(s_row, s_col);
        return;
    }
    if (c == '\t') {
        do {
            vga_putchar(' ');
        } while (s_col % 4 != 0 && s_col < VGA_WIDTH);
        return;
    }
    if (c < 32 || c > 126)
        c = '?';

    VGA_MEM[s_row * VGA_WIDTH + s_col] = (uint16_t)s_attr << 8 | (uint16_t)c;
    s_col++;
    if (s_col >= VGA_WIDTH) {
        s_col = 0;
        s_row++;
        if (s_row >= VGA_HEIGHT) {
            vga_scroll_one();
            s_row = VGA_HEIGHT - 1;
        }
    }
    vga_hw_cursor(s_row, s_col);
}

void vga_puts(const char *s)
{
    if (!s)
        return;
    while (*s)
        vga_putchar((unsigned char)*s++);
}
