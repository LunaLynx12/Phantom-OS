#ifndef VGA_H
#define VGA_H

#include <stdint.h>

#define VGA_WIDTH   80
#define VGA_HEIGHT  25
#define VGA_MEM     ((volatile uint16_t *)0xB8000)

#define VGA_DEFAULT_ATTR 0x0F /* light grey on black */

void vga_init(void);
void vga_clear(void);
void vga_putchar(unsigned char c);
void vga_puts(const char *s);
void vga_set_attr(uint8_t attr);
void vga_move_cursor(unsigned row, unsigned col);
void vga_get_cursor(unsigned *row, unsigned *col);

#endif
