/*
 * VMM: CR3=PML4 → PDPT → PD → PT. vmm_map uses current CR3.
 * vmm_map_at(pml4, ...) maps in an arbitrary address space.
 */
#include "kernel/vmm.h"
#include "kernel/pmm.h"
#include "kernel/printk.h"
#include <stdint.h>

#define KERNEL_PML4_INDEX 256u

#define IX4(va) (((va) >> 39) & 0x1FFu)
#define IX3(va) (((va) >> 30) & 0x1FFu)
#define IX2(va) (((va) >> 21) & 0x1FFu)
#define IX1(va) (((va) >> 12) & 0x1FFu)

#define MASK       0xFFFFFFFFFFFFF000ull
#define ENTRY_RW   ((uint64_t)PAGE_PRESENT | (uint64_t)PAGE_WRITABLE)

/* Boot PD at 0x9000 (stage2); indices 0..15 = kernel 2MiB huge, 16..31 = user huge */
#define BOOT_PD_PHYS 0x9000ull

static uintptr_t s_kernel_cr3;

static inline uintptr_t cr3_phys(void)
{
    uintptr_t c;
    __asm__ volatile("mov %%cr3, %0" : "=r"(c));
    return c & MASK;
}

static inline void invlpg_va(uintptr_t virt)
{
    __asm__ volatile("invlpg (%0)" : : "r"(virt) : "memory");
}

static volatile uint64_t *tbl(uintptr_t phys)
{
    return (volatile uint64_t *)phys;
}

static void frame_zero(uintptr_t pa)
{
    uint8_t *p = (uint8_t *)pa;
    unsigned i;
    for (i = 0; i < PMM_FRAME_SIZE; i++)
        p[i] = 0;
}

#define HUGE_PA(e) ((uint64_t)(e) & 0xFFFFFFFFFFE00000ull)

#define PD_USER_START 16u

static void split_huge_pd_at(uintptr_t pda, unsigned i2, uint64_t huge_ent)
{
    uintptr_t pt;
    uint64_t base, pte_flags;
    unsigned j;
    uintptr_t cr3v;

    pt = (uintptr_t)pmm_alloc_frame();
    if (!pt)
        return;
    frame_zero(pt);
    base = HUGE_PA(huge_ent);
    pte_flags = huge_ent & ((uint64_t)PAGE_PRESENT | (uint64_t)PAGE_WRITABLE | (uint64_t)PAGE_USER);
    for (j = 0; j < 512u; j++)
        tbl(pt)[j] = (uint64_t)(base + (uint64_t)j * 4096u) | pte_flags;
    __asm__ volatile("" ::: "memory");
    tbl(pda)[i2] = (uint64_t)(pt & MASK) | ENTRY_RW | (huge_ent & (uint64_t)PAGE_USER);
    __asm__ volatile("" ::: "memory");
    __asm__ volatile("mov %%cr3, %0" : "=r"(cr3v));
    __asm__ volatile("mov %0, %%cr3" : : "r"(cr3v) : "memory");
}

static int ensure_pt_at(uintptr_t pda, unsigned i2, int user_walk)
{
    uintptr_t pt;
    uint64_t ent;
    uint64_t link_flags;

    ent = tbl(pda)[i2];
    if (ent & PAGE_PRESENT) {
        if (ent & PAGE_HUGE) {
            split_huge_pd_at(pda, i2, ent);
            ent = tbl(pda)[i2];
            if (ent & PAGE_HUGE)
                return -1;
        }
        return 0;
    }
    pt = (uintptr_t)pmm_alloc_frame();
    if (!pt)
        return -1;
    frame_zero(pt);
    link_flags = ENTRY_RW | (user_walk ? (uint64_t)PAGE_USER : 0);
    tbl(pda)[i2] = (uint64_t)(pt & MASK) | link_flags;
    __asm__ volatile("" ::: "memory");
    return 0;
}

void vmm_init(void)
{
    uintptr_t pml4a, pdpta;
    uintptr_t cr3v;

    s_kernel_cr3 = cr3_phys();

    pml4a = s_kernel_cr3;
    tbl(pml4a)[0] |= (uint64_t)PAGE_USER;
    pdpta = (uintptr_t)(tbl(pml4a)[0] & MASK);
    tbl(pdpta)[0] |= (uint64_t)PAGE_USER;
    __asm__ volatile("mov %%cr3, %0" : "=r"(cr3v));
    __asm__ volatile("mov %0, %%cr3" : : "r"(cr3v) : "memory");
}

uintptr_t vmm_kernel_cr3(void)
{
    return s_kernel_cr3;
}

int vmm_map_at(uintptr_t pml4_phys, uint64_t virt, uint64_t phys, uint64_t flags)
{
    uintptr_t pml4a, pdpta, pda;
    unsigned i4, i3, i2, i1;
    uint64_t leaf;

    if ((virt | phys) & 0xFFFu)
        return -1;

    i4 = IX4(virt);
    i3 = IX3(virt);
    i2 = IX2(virt);
    i1 = IX1(virt);

    pml4a = pml4_phys & MASK;
    if (!(tbl(pml4a)[i4] & PAGE_PRESENT))
        return -1;
    pdpta = (uintptr_t)(tbl(pml4a)[i4] & MASK);
    if (!(tbl(pdpta)[i3] & PAGE_PRESENT))
        return -1;
    pda = (uintptr_t)(tbl(pdpta)[i3] & MASK);

    if (ensure_pt_at(pda, i2, (flags & PAGE_USER) || (i2 >= PD_USER_START)) != 0)
        return -1;

    leaf = (phys & MASK) | ENTRY_RW;
    if (flags & PAGE_USER)
        leaf |= (uint64_t)PAGE_USER;
    if (!(flags & PAGE_WRITABLE))
        leaf &= ~(uint64_t)PAGE_WRITABLE;

    {
        uintptr_t pta = (uintptr_t)(tbl(pda)[i2] & MASK);
        tbl(pta)[i1] = leaf;
        __asm__ volatile("" ::: "memory");
    }
    return 0;
}

uint64_t vmm_create_user_address_space(void)
{
    uintptr_t pml4, kpml4;
    unsigned i;

    pml4 = (uintptr_t)pmm_alloc_frame();
    if (!pml4)
        return 0;
    frame_zero(pml4);
    kpml4 = s_kernel_cr3;
    /*
     * Share kernel PML4[0] so user CR3 sees the same live PDPT/PD as the kernel
     * (kmalloc splits, syscall PTs, RSP0 stacks). A stale boot PD copy left
     * 0x1000000+ unmapped or wrong vs kernel — #PF on privilege transition → #DF.
     */
    tbl(pml4)[0] = tbl(kpml4)[0];
    for (i = KERNEL_PML4_INDEX; i < 512u; i++)
        tbl(pml4)[i] = tbl(kpml4)[i];
    printk("user AS: shared kernel PML4[0] + hi half [%u..511]\n", KERNEL_PML4_INDEX);
    return (uint64_t)pml4;
}

int vmm_map(uint64_t virt, uint64_t phys, uint64_t flags)
{
    return vmm_map_at(cr3_phys(), virt, phys, flags);
}

uint64_t vmm_pte_lookup_at(uintptr_t pml4_phys, uintptr_t virt)
{
    uintptr_t pml4a, pdpta, pda, pta;
    unsigned i4, i3, i2, i1;
    uint64_t ent;

    i4 = IX4(virt);
    i3 = IX3(virt);
    i2 = IX2(virt);
    i1 = IX1(virt);
    pml4a = pml4_phys & MASK;
    if (!(tbl(pml4a)[i4] & PAGE_PRESENT))
        return 0;
    pdpta = (uintptr_t)(tbl(pml4a)[i4] & MASK);
    if (!(tbl(pdpta)[i3] & PAGE_PRESENT))
        return 0;
    pda = (uintptr_t)(tbl(pdpta)[i3] & MASK);
    ent = tbl(pda)[i2];
    if (!(ent & PAGE_PRESENT))
        return 0;
    if (ent & PAGE_HUGE)
        return ent;
    pta = (uintptr_t)(ent & MASK);
    return tbl(pta)[i1];
}

uint64_t vmm_pte_lookup(uintptr_t virt)
{
    return vmm_pte_lookup_at(cr3_phys(), virt);
}

void vmm_unmap(uint64_t virt)
{
    uintptr_t pml4a, pdpta, pda;
    unsigned i4, i3, i2, i1;

    if (virt & 0xFFFu)
        return;
    i4 = IX4(virt);
    i3 = IX3(virt);
    i2 = IX2(virt);
    i1 = IX1(virt);

    pml4a = cr3_phys();
    if (!(tbl(pml4a)[i4] & PAGE_PRESENT))
        return;
    pdpta = (uintptr_t)(tbl(pml4a)[i4] & MASK);
    if (!(tbl(pdpta)[i3] & PAGE_PRESENT))
        return;
    pda = (uintptr_t)(tbl(pdpta)[i3] & MASK);
    if (!(tbl(pda)[i2] & PAGE_PRESENT) || (tbl(pda)[i2] & PAGE_HUGE))
        return;
    tbl((uintptr_t)(tbl(pda)[i2] & MASK))[i1] = 0;
    __asm__ volatile("" ::: "memory");
    invlpg_va((uintptr_t)virt);
}
