#include "kernel/intr.h"
#include "kernel/idt.h"
#include "drivers/vga.h"
#include "kernel/printk.h"
#include "kernel/pic.h"
#include "kernel/task.h"
#include "drivers/keyboard.h"
#include <stdint.h>

volatile uint64_t timer_ticks;

static inline void outb(uint16_t port, uint8_t v)
{
    __asm__ volatile("outb %b0, %%dx" : : "a"(v), "d"(port) : "memory");
}

void pit_init(uint32_t frequency_hz)
{
    uint32_t div;
#define PIT_CHANNEL0 0x40
#define PIT_CMD      0x43
#define PIT_BASE_HZ  1193182u
    if (frequency_hz < 19)
        frequency_hz = 19;
    if (frequency_hz > PIT_BASE_HZ)
        frequency_hz = PIT_BASE_HZ;
    div = PIT_BASE_HZ / frequency_hz;
    if (div > 65535)
        div = 65535;
    outb(PIT_CMD, 0x36);
    outb(PIT_CHANNEL0, (uint8_t)(div & 0xFF));
    outb(PIT_CHANNEL0, (uint8_t)(div >> 8));
}

extern void irq0_entry(void);
extern void irq1(void);
extern void irq2(void);
extern void irq3(void);
extern void irq4(void);
extern void irq5(void);
extern void irq6(void);
extern void irq7(void);
extern void irq8(void);
extern void irq9(void);
extern void irq10(void);
extern void irq11(void);
extern void irq12(void);
extern void irq13(void);
extern void irq14(void);
extern void irq15(void);

void irq0_handler(void *frame)
{
    (void)frame;
    timer_ticks++;
    pic_send_eoi(0);
}

void irq_install(void)
{
    idt_set_gate(32, irq0_entry, IDT_KERNEL_CS, IDT_GATE_INT);
    idt_set_gate(33, irq1,  IDT_KERNEL_CS, IDT_GATE_INT);
    idt_set_gate(34, irq2,  IDT_KERNEL_CS, IDT_GATE_INT);
    idt_set_gate(35, irq3,  IDT_KERNEL_CS, IDT_GATE_INT);
    idt_set_gate(36, irq4,  IDT_KERNEL_CS, IDT_GATE_INT);
    idt_set_gate(37, irq5,  IDT_KERNEL_CS, IDT_GATE_INT);
    idt_set_gate(38, irq6,  IDT_KERNEL_CS, IDT_GATE_INT);
    idt_set_gate(39, irq7,  IDT_KERNEL_CS, IDT_GATE_INT);
    idt_set_gate(40, irq8,  IDT_KERNEL_CS, IDT_GATE_INT);
    idt_set_gate(41, irq9,  IDT_KERNEL_CS, IDT_GATE_INT);
    idt_set_gate(42, irq10, IDT_KERNEL_CS, IDT_GATE_INT);
    idt_set_gate(43, irq11, IDT_KERNEL_CS, IDT_GATE_INT);
    idt_set_gate(44, irq12, IDT_KERNEL_CS, IDT_GATE_INT);
    idt_set_gate(45, irq13, IDT_KERNEL_CS, IDT_GATE_INT);
    idt_set_gate(46, irq14, IDT_KERNEL_CS, IDT_GATE_INT);
    idt_set_gate(47, irq15, IDT_KERNEL_CS, IDT_GATE_INT);
    idt_load();
}

static void exception_handler(struct intr_frame *f)
{
    uint64_t cr2 = 0;

    __asm__ volatile("cli");
    vga_set_attr(0x4F);

    switch (f->vector) {
    case 6:
        printk("\n\nUNDEFINED OPCODE (#UD)\n");
        break;
    case 8:
        printk("\n\nDOUBLE FAULT (#DF)\n");
        break;
    case 13:
        printk("\n\nGENERAL PROTECTION (#GP)\n");
        break;
    case 14:
        printk("\n\nPAGE FAULT\n");
        __asm__ volatile("mov %%cr2, %0" : "=r"(cr2));
        printk("cr2=%lx\n", (unsigned long)cr2);
        break;
    default:
        printk("\n\nEXCEPTION vec=%llu\n", (unsigned long long)f->vector);
        if (f->vector == 14u) {
            __asm__ volatile("mov %%cr2, %0" : "=r"(cr2));
            printk("cr2=%lx\n", (unsigned long)cr2);
        }
        break;
    }

    printk("err=%lx\n", (unsigned long)f->error_code);
    printk("rip=%lx cs=%lx rflags=%lx\n", (unsigned long)f->rip,
           (unsigned long)f->cs, (unsigned long)f->rflags);
    for (;;)
        __asm__ volatile("cli; hlt");
}

void interrupt_dispatch(struct intr_frame *f)
{
    /* PIC remap: 32-47. Fast path: no printk (C on IRQ stack risks nested fault). */
    if (f->vector >= 32u && f->vector < 48u) {
        uint8_t irq = (uint8_t)(f->vector - 32u);
        if (irq == 0u) {
            pic_send_eoi(0);
            return;
        }
        if (irq == 1u)
            keyboard_handler();
        pic_send_eoi(irq);
        return;
    }
    if (f->vector < 32u) {
        printk("INT vec=%llu rip=%llx\n", (unsigned long long)f->vector,
               (unsigned long long)f->rip);
        exception_handler(f);
        return;
    }
    printk("INT vec=%llu rip=%llx\n", (unsigned long long)f->vector,
           (unsigned long long)f->rip);
    vga_set_attr(0x4E);
    exception_handler(f);
}
