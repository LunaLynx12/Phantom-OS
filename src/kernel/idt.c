#include "kernel/idt.h"
#include "kernel/printk.h"

struct idt_entry idt[IDT_ENTRIES] __attribute__((aligned(16)));

/* lidt: 2-byte limit + 8-byte base (no padding between) */
struct idtr {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed));

_Static_assert(sizeof(struct idtr) == 10, "idtr must be 10 bytes for lidt");

static struct idtr idtr;

void idt_set_gate_ist(unsigned int vec, void (*handler)(void), uint16_t sel,
                      uint8_t flags, uint8_t ist)
{
    uintptr_t p = (uintptr_t)handler;
    idt[vec].offset_low   = (uint16_t)(p & 0xFFFFu);
    idt[vec].selector     = sel;
    idt[vec].ist          = (uint8_t)(ist & 7u);
    idt[vec].type_attr    = flags;
    idt[vec].offset_mid   = (uint16_t)((p >> 16) & 0xFFFFu);
    idt[vec].offset_high  = (uint32_t)(p >> 32);
    idt[vec].zero         = 0u;
}

void idt_set_gate(unsigned int vec, void (*handler)(void), uint16_t sel, uint8_t flags)
{
    idt_set_gate_ist(vec, handler, sel, flags, 0);
}

void idt_load(void)
{
    idtr.limit = (uint16_t)(sizeof(idt) - 1u);
    idtr.base  = (uint64_t)(uintptr_t)idt;
    printk("IDT base=%lx limit=%x entries=%zu\n", (unsigned long)idtr.base,
           (unsigned)idtr.limit, sizeof(idt) / sizeof(idt[0]));
    __asm__ volatile("lidt %0" : : "m"(idtr) : "memory");
}

extern void isr0(void);  extern void isr1(void);  extern void isr2(void);
extern void isr3(void);  extern void isr4(void);  extern void isr5(void);
extern void isr6(void);  extern void isr7(void);  extern void isr8(void);
extern void isr9(void);  extern void isr10(void); extern void isr11(void);
extern void isr12(void); extern void isr13(void); extern void isr14(void);
extern void isr15(void); extern void isr16(void); extern void isr17(void);
extern void isr18(void); extern void isr19(void); extern void isr20(void);
extern void isr21(void); extern void isr22(void); extern void isr23(void);
extern void isr24(void); extern void isr25(void); extern void isr26(void);
extern void isr27(void); extern void isr28(void); extern void isr29(void);
extern void isr30(void); extern void isr31(void);
extern void (*idt_hi_isr_table[])(void);

void idt_init(void)
{
    unsigned i;
    for (i = 0; i < IDT_ENTRIES; i++) {
        idt[i].offset_low = idt[i].offset_mid = 0;
        idt[i].offset_high = 0;
        idt[i].selector = 0;
        idt[i].ist = 0;
        idt[i].type_attr = 0;
        idt[i].zero = 0;
    }

#define IGATE(n, h) idt_set_gate((n), (h), IDT_KERNEL_CS, IDT_GATE_INT)
    IGATE(0,  isr0);
    IGATE(1,  isr1);
    IGATE(2,  isr2);
    IGATE(3,  isr3);
    IGATE(4,  isr4);
    IGATE(5,  isr5);
    IGATE(6,  isr6);
    IGATE(7,  isr7);
    /* #DF: IST1 so nested stack failure still has a stack */
    idt_set_gate_ist(8, isr8, IDT_KERNEL_CS, IDT_GATE_INT, 1);
    IGATE(9,  isr9);
    IGATE(10, isr10);
    IGATE(11, isr11);
    IGATE(12, isr12);
    IGATE(13, isr13);
    IGATE(14, isr14);
    IGATE(15, isr15);
    IGATE(16, isr16);
    IGATE(17, isr17);
    IGATE(18, isr18);
    IGATE(19, isr19);
    IGATE(20, isr20);
    IGATE(21, isr21);
    IGATE(22, isr22);
    IGATE(23, isr23);
    IGATE(24, isr24);
    IGATE(25, isr25);
    IGATE(26, isr26);
    IGATE(27, isr27);
    IGATE(28, isr28);
    IGATE(29, isr29);
    IGATE(30, isr30);
    IGATE(31, isr31);
#undef IGATE

    /*
     * Vectors 32-47: IRQ0 uses irq0_entry (minimal frame); irq1..15 intr_common.
     * After remap IRQ0 -> 32. Table: irq0_entry + irq1..15,
     * then isr48..isr255 (224 dq in intr.asm idt_hi_isr_table).
     */
    for (i = 32; i < 256; i++)
        idt_set_gate(i, idt_hi_isr_table[i - 32], IDT_KERNEL_CS, IDT_GATE_INT);
    printk("IDT: gates 32-47 (PIC) + 48-255 installed\n");

    idt_load();
}
