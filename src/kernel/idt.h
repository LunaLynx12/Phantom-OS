#ifndef IDT_H
#define IDT_H

#include <stdint.h>

/*
 * x86-64 IDT gate (16 bytes). Intel order: off_lo, sel, IST|0, type, off_mid, off_hi, rsvd.
 */
struct idt_entry {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t  ist;        /* bits 0-2 only; bits 3-7 must be 0 */
    uint8_t  type_attr;  /* 0x8E = present, DPL0, 64-bit interrupt gate */
    uint16_t offset_mid;
    uint32_t offset_high;
    uint32_t zero;
} __attribute__((packed));

_Static_assert(sizeof(struct idt_entry) == 16, "idt_entry size");

#define IDT_ENTRIES 256
/*
 * GDT[3] = 64-bit kernel code @ 0x18. Do not use 0x08 (32-bit code) for long-mode IDT.
 */
#define IDT_KERNEL_CS 0x18u
#define IDT_GATE_INT  0x8Eu

void idt_set_gate(unsigned int vec, void (*handler)(void), uint16_t sel, uint8_t flags);
void idt_set_gate_ist(unsigned int vec, void (*handler)(void), uint16_t sel,
                      uint8_t flags, uint8_t ist);
void idt_init(void);
void idt_load(void);

#endif
