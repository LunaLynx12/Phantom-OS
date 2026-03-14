/* printk — freestanding; 32/64-bit formats for debugging */
#include "drivers/vga.h"
#include <stdarg.h>
#include <stdint.h>

static const char dig_lower[] = "0123456789abcdef";

/* 64-bit hex, fixed 16 digits (leading zeros) */
static void print_hex64(uint64_t value, int upper)
{
    int i;
    const char *d = upper ? "0123456789ABCDEF" : dig_lower;
    for (i = 60; i >= 0; i -= 4)
        vga_putchar((unsigned char)d[(value >> i) & 0xF]);
}

/* 64-bit hex, no leading-zero trim (variable width) — same as fixed 16 for full width */
static void print_hex64_trim(uint64_t value, int upper)
{
    char buf[16];
    int n = 0;
    const char *dig = upper ? "0123456789ABCDEF" : dig_lower;
    if (value == 0) {
        vga_putchar('0');
        return;
    }
    while (value && n < 16) {
        buf[n++] = dig[value & 0xF];
        value >>= 4;
    }
    while (n > 0)
        vga_putchar((unsigned char)buf[--n]);
}

static void print_dec64(uint64_t value)
{
    char buf[24];
    int i = 0;
    if (value == 0) {
        vga_putchar('0');
        return;
    }
    while (value && i < (int)sizeof(buf)) {
        buf[i++] = (char)('0' + (value % 10));
        value /= 10;
    }
    while (i > 0)
        vga_putchar((unsigned char)buf[--i]);
}

static void put_uint32(unsigned v, unsigned base, int upper)
{
    char buf[12];
    int i = 0;
    const char *d = upper ? "0123456789ABCDEF" : dig_lower;
    if (v == 0) {
        vga_putchar('0');
        return;
    }
    while (v && i < (int)sizeof(buf)) {
        buf[i++] = d[v % base];
        v /= base;
    }
    while (i > 0)
        vga_putchar((unsigned char)buf[--i]);
}

static void put_int32(int v)
{
    if (v < 0) {
        vga_putchar('-');
        v = -v;
    }
    print_dec64((uint32_t)v);
}

void printk(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);

    while (*fmt) {
        if (*fmt != '%') {
            vga_putchar((unsigned char)*fmt++);
            continue;
        }
        fmt++;
        if (*fmt == '%') {
            vga_putchar('%');
            fmt++;
            continue;
        }

        /* %02x — two hex digits (byte); width prefix otherwise unsupported → literal */
        if (fmt[0] == '0' && fmt[1] == '2' && fmt[2] == 'x') {
            unsigned v = (unsigned)va_arg(ap, unsigned int) & 0xFFu;
            fmt += 3;
            vga_putchar((unsigned char)dig_lower[v >> 4]);
            vga_putchar((unsigned char)dig_lower[v & 0xF]);
            continue;
        }

        /* %llx %llu %lld */
        if (fmt[0] == 'l' && fmt[1] == 'l') {
            fmt += 2;
            if (*fmt == 'x') {
                print_hex64(va_arg(ap, uint64_t), 0);
                fmt++;
                continue;
            }
            if (*fmt == 'X') {
                print_hex64(va_arg(ap, uint64_t), 1);
                fmt++;
                continue;
            }
            if (*fmt == 'u') {
                print_dec64(va_arg(ap, uint64_t));
                fmt++;
                continue;
            }
            if (*fmt == 'd') {
                int64_t v = va_arg(ap, int64_t);
                if (v < 0) {
                    vga_putchar('-');
                    print_dec64((uint64_t)(-(v + 1)) + 1);
                } else
                    print_dec64((uint64_t)v);
                fmt++;
                continue;
            }
            fmt -= 2;
        }

        /* %lx %lu (long = 64-bit on x86_64) */
        if (*fmt == 'l') {
            fmt++;
            if (*fmt == 'x') {
                print_hex64(va_arg(ap, unsigned long), 0);
                fmt++;
                continue;
            }
            if (*fmt == 'X') {
                print_hex64(va_arg(ap, unsigned long), 1);
                fmt++;
                continue;
            }
            if (*fmt == 'u') {
                print_dec64(va_arg(ap, unsigned long));
                fmt++;
                continue;
            }
            if (*fmt == 'd') {
                long v = va_arg(ap, long);
                if (v < 0) {
                    vga_putchar('-');
                    print_dec64((uint64_t)(unsigned long)(-v));
                } else
                    print_dec64((uint64_t)(unsigned long)v);
                fmt++;
                continue;
            }
            fmt--;
        }

        if (*fmt == 's') {
            const char *s = va_arg(ap, const char *);
            vga_puts(s ? s : "(null)");
            fmt++;
            continue;
        }
        if (*fmt == 'c') {
            vga_putchar((unsigned char)va_arg(ap, int));
            fmt++;
            continue;
        }
        if (*fmt == 'd' || *fmt == 'i') {
            put_int32(va_arg(ap, int));
            fmt++;
            continue;
        }
        if (*fmt == 'u') {
            put_uint32(va_arg(ap, unsigned int), 10, 0);
            fmt++;
            continue;
        }
        if (*fmt == 'x') {
            put_uint32(va_arg(ap, unsigned int), 16, 0);
            fmt++;
            continue;
        }
        if (*fmt == 'X') {
            put_uint32(va_arg(ap, unsigned int), 16, 1);
            fmt++;
            continue;
        }
        if (*fmt == 'p') {
            vga_puts("0x");
            print_hex64_trim((uint64_t)(uintptr_t)va_arg(ap, void *), 0);
            fmt++;
            continue;
        }

        vga_putchar('%');
        if (*fmt)
            vga_putchar((unsigned char)*fmt++);
    }
    va_end(ap);
}
