/*
 * Phantom OS — GDT + 64-bit TSS (IA-32e). TSS descriptor is 16 bytes (two GDT slots); LTR uses
 * selector 0x28 (index 5). Byte 5 = 0x89 before LTR; CPU sets busy -> 0x8B after LTR.
 * QEMU "TSS32-busy" often means legacy naming for type nibble B; long mode still
 * uses 64-bit TSS if this 16-byte layout + LMA are correct.
 */
#include "kernel/tss.h"
#include "kernel/printk.h"
#include <stddef.h>
#include <stdint.h>

_Static_assert(sizeof(tss64_t) >= 104u, "64-bit TSS min 104 bytes");

extern uint64_t bootstrap_kstack_cache;

static tss64_t tss __attribute__((aligned(16)));
#define IST_STACK_PAGES 4u
static uint64_t ist_stack[512 * IST_STACK_PAGES] __attribute__((aligned(16)));
#define DF_IST_PAGES 2u
static uint64_t df_ist_stack[512 * DF_IST_PAGES] __attribute__((aligned(16)));

/*
 * Intel 16-byte system segment descriptor for 64-bit TSS (must occupy two slots).
 * After byte 7 comes base[63:32] then reserved 0 — not an 8-byte 32-bit TSS only.
 */
struct gdt_tss_desc {
    uint16_t limit0;
    uint16_t base0;
    uint8_t base1;
    uint8_t type;   /* 0x89 = P | DPL0 | S=0 | type 9 = Available 64-bit TSS */
    uint8_t limit1; /* bits0-3 = limit 19:16; G=D/B=L=AVL = 0 */
    uint8_t base2;
    uint32_t base3;
    uint32_t zero;
} __attribute__((packed));

_Static_assert(sizeof(struct gdt_tss_desc) == 16u, "TSS GDT entry is 16 bytes");

/* GDT in .data so TSS 16-byte descriptor is not lost to BSS ordering; limit covers all */
static uint64_t gdt[11] __attribute__((section(".data"), aligned(8))) = {
    0,
    0x00CF9A000000FFFFull,
    0x00CF92000000FFFFull,
    0x00209A0000000000ull,
    0x00CF92000000FFFFull,
    0,
    0,
    0x00C0F2000000FFFFull,
    0x0020FA0000000000ull,
    0,
    0,
};

static struct {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed)) gdt_desc;

static void lgdt_ptr(const void *ptr)
{
    __asm__ volatile("lgdt (%0)" : : "r"(ptr) : "memory");
}

static void ltr_sel(uint16_t sel)
{
    __asm__ volatile("ltr %0" : : "r"(sel) : "memory");
}

static void install_tss_descriptor(const tss64_t *tp, uint32_t lim)
{
    struct gdt_tss_desc d;
    uintptr_t base = (uintptr_t)tp;
    unsigned i;

    for (i = 0; i < sizeof(d); i++)
        ((uint8_t *)&d)[i] = 0;
    d.limit0 = (uint16_t)(lim & 0xFFFFu);
    d.base0 = (uint16_t)(base & 0xFFFFu);
    d.base1 = (uint8_t)((base >> 16) & 0xFFu);
    d.type = 0x89u;
    d.limit1 = (uint8_t)((lim >> 16) & 0x0Fu);
    d.base2 = (uint8_t)((base >> 24) & 0xFFu);
    d.base3 = (uint32_t)(base >> 32);
    d.zero = 0u;
    for (i = 0; i < 16u; i++)
        ((uint8_t *)&gdt[5])[i] = ((uint8_t *)&d)[i];
    __asm__ volatile("" ::: "memory");
}

uint64_t tss_bootstrap_rsp(void)
{
    return (uint64_t)(uintptr_t)(ist_stack + (sizeof(ist_stack) / sizeof(ist_stack[0]))) &
           ~15ull;
}

void tss_set_rsp0(uint64_t rsp0_top)
{
    if (rsp0_top >= 0x10000ull && (rsp0_top & 7ull) == 0)
        tss.rsp0 = rsp0_top;
    else if (rsp0_top == 0)
        ;
    else
        tss.rsp0 = tss_bootstrap_rsp();
}

uint64_t tss_get_rsp0(void)
{
    return tss.rsp0;
}

void tss_init(void)
{
    uintptr_t rsp0;
    unsigned i;
    uint8_t *b;
    const uint32_t lim = (uint32_t)sizeof(tss64_t) - 1u;

    b = (uint8_t *)&tss;
    for (i = 0; i < sizeof(tss); i++)
        b[i] = 0;
    rsp0 = (uintptr_t)(ist_stack + (sizeof(ist_stack) / sizeof(ist_stack[0])));
    rsp0 &= ~15ull;
    tss.rsp0 = rsp0;
    tss.ist1 =
        ((uint64_t)(uintptr_t)(df_ist_stack + sizeof(df_ist_stack) / sizeof(df_ist_stack[0]))) &
        ~15ull;
    tss.iomap_base = sizeof(tss64_t);

    install_tss_descriptor(&tss, lim);

    printk("GDT TSS 16B @idx5: %02x %02x %02x %02x %02x %02x %02x %02x | %02x %02x %02x %02x %02x %02x %02x %02x\n",
           ((uint8_t *)&gdt[5])[0], ((uint8_t *)&gdt[5])[1], ((uint8_t *)&gdt[5])[2],
           ((uint8_t *)&gdt[5])[3], ((uint8_t *)&gdt[5])[4], ((uint8_t *)&gdt[5])[5],
           ((uint8_t *)&gdt[5])[6], ((uint8_t *)&gdt[5])[7], ((uint8_t *)&gdt[6])[0],
           ((uint8_t *)&gdt[6])[1], ((uint8_t *)&gdt[6])[2], ((uint8_t *)&gdt[6])[3],
           ((uint8_t *)&gdt[6])[4], ((uint8_t *)&gdt[6])[5], ((uint8_t *)&gdt[6])[6],
           ((uint8_t *)&gdt[6])[7]);
    printk("TSS *base=%p lim=%u type@+5 expect 89 pre-LTR\n", (void *)&tss, (unsigned)lim);

    gdt_desc.limit = (uint16_t)(sizeof(gdt) - 1u);
    gdt_desc.base = (uint64_t)(uintptr_t)gdt;
    lgdt_ptr(&gdt_desc);
    ltr_sel(GDT_TSS_SEL);
    bootstrap_kstack_cache = tss_bootstrap_rsp();
}
