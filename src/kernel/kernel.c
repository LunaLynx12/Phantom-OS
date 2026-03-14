#include "drivers/vga.h"
#include "drivers/keyboard.h"
#include "kernel/printk.h"
#include "kernel/tss.h"
#include "kernel/idt.h"
#include "kernel/pic.h"
#include "kernel/irq.h"
#include "kernel/pmm.h"
#include "kernel/vmm.h"
#include "kernel/kmalloc.h"
#include "kernel/task.h"
#include "kernel/syscall.h"

void kernel_main(void)
{
    vga_init();
    vga_clear();
    tss_init();
    idt_init();
    /*
     * Default PIC maps IRQ0..7 to vectors 8..15 — same as #DF (8). Remap before
     * any sti or timer, or IRQ0 runs isr8 (INTR_ERR) without a CPU error code → bad iretq → triple fault.
     */
    pic_remap();
    irq_install();
    pit_init(100);
    /* Stabilization: mask all IRQs (no PIT delivery); SYSRET also clears IF */
    pic_mask_all();

    printk("Phantom OS - syscall demo (IRQs masked)\n");
    pmm_init();
    vmm_init();
    kmalloc_init();

    task_init();
    if (!idle_task.kstack_top) {
        printk("task_init failed\n");
        for (;;)
            __asm__ volatile("cli; hlt");
    }
    tss_set_rsp0(idle_task.kstack_top);

    syscall_init();
    syscall_debug_stacks();
    printk("entering user mode (CR3=user AS)...\n");
    {
        volatile uint64_t *pk = (volatile uint64_t *)(vmm_kernel_cr3() & ~0xFFFull);
        volatile uint64_t *pu;
        uint64_t rsp0 = tss_get_rsp0();
        uintptr_t upml4 = (uintptr_t)(syscall_initial_user_cr3 & ~0xFFFull);
        uint64_t pte_k = vmm_pte_lookup((uintptr_t)rsp0);
        uint64_t pte_u = vmm_pte_lookup_at(upml4, (uintptr_t)rsp0);
        pu = (volatile uint64_t *)upml4;
        printk("PTE rsp0: kernel_cr3 pte=%llx %s\n", (unsigned long long)pte_k,
               (pte_k & PAGE_PRESENT) ? "P" : "MISSING");
        printk("PTE rsp0: user_pml4 pte=%llx %s (walk user AS, no CR3 switch)\n",
               (unsigned long long)pte_u, (pte_u & PAGE_PRESENT) ? "P" : "MISSING");
        printk("PML4[0] kernel=%llx user=%llx %s\n", (unsigned long long)pk[0],
               (unsigned long long)pu[0], (pk[0] == pu[0]) ? "SHARED" : "MISMATCH");
    }

    /*
     * Maskable IRQ + IF=0 before user: otherwise PIT IRQ0 must hit vector 32 (pic_remap).
     * Default PIC IRQ0 -> vec 8 collides with #DF; isr8 expects CPU error code -> bad iretq.
     */
    pic_mask_all();
    __asm__ volatile("cli" ::: "memory");
    __asm__ volatile("mov %0, %%cr3" : : "r"(syscall_initial_user_cr3 & ~0xFFFull) : "memory");
    user_mode_jump(USER_ENTRY_VA, USER_STACK_VA);
    for (;;)
        __asm__ volatile("cli; hlt");
}
