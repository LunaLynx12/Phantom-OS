#include "kernel/syscall.h"
#include "kernel/uaccess.h"
#include "kernel/vmm.h"
#include "drivers/vga.h"
#include "kernel/tss.h"
#include "kernel/task.h"
#include "kernel/pmm.h"
#include "kernel/printk.h"
#include <stddef.h>
#include <stdint.h>

#define MSR_EFER  0xC0000080u
#define MSR_STAR  0xC0000081u
#define MSR_LSTAR 0xC0000082u
#define MSR_FMASK 0xC0000084u
#define EFER_SCE  (1u << 0)

#define SYS_PRINT_MAX 128u

extern void syscall_entry(void);
extern char user_blob_start[];
extern char user_blob_end[];

uint64_t syscall_initial_user_cr3;

int syscall_install_user_as(uint64_t pml4)
{
    uintptr_t va;
    size_t n = (size_t)(user_blob_end - user_blob_start);
    size_t i;
    void *f;
    uintptr_t kcr3 = vmm_kernel_cr3();

    if (!pml4 || n == 0)
        return -1;
    for (va = USER_ENTRY_VA; va < USER_ENTRY_VA + n; va += PMM_FRAME_SIZE) {
        f = pmm_alloc_frame();
        if (!f || vmm_map_at((uintptr_t)pml4, va, (uint64_t)(uintptr_t)f,
                             PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER) != 0)
            return -1;
    }
    {
        unsigned p;
        const uint64_t fl = PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;
        for (p = 0; p < USER_STACK_NUM_PAGES; p++) {
            va = (uintptr_t)(USER_STACK_PAGES_BASE + (uint64_t)p * PMM_FRAME_SIZE);
            f = pmm_alloc_frame();
            if (!f || vmm_map_at((uintptr_t)pml4, va, (uint64_t)(uintptr_t)f, fl) != 0)
                return -1;
        }
    }

    __asm__ volatile("mov %0, %%cr3" : : "r"(pml4 & ~0xFFFull) : "memory");
    {
        volatile unsigned char *userp = (volatile unsigned char *)USER_ENTRY_VA;
        for (i = 0; i < n; i++)
            userp[i] = (unsigned char)user_blob_start[i];
    }
    __asm__ volatile("mov %0, %%cr3" : : "r"(kcr3) : "memory");
    return 0;
}

static void wrmsr(uint32_t msr, uint64_t v)
{
    uint32_t lo = (uint32_t)v, hi = (uint32_t)(v >> 32);
    __asm__ volatile("wrmsr" : : "c"(msr), "a"(lo), "d"(hi) : "memory");
}

static uint64_t rdmsr(uint32_t msr)
{
    uint32_t lo, hi;
    __asm__ volatile("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
    return (uint64_t)lo | ((uint64_t)hi << 32);
}

static syscall_fn_t syscall_table[256];

static long sys_putchar(uint64_t ch, uint64_t, uint64_t, uint64_t, uint64_t,
                        uint64_t)
{
    vga_putchar((unsigned char)(ch & 0xFFu));
    return 0;
}

static long sys_exit(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                     uint64_t)
{
    __asm__ volatile("cli; hlt");
    return 0;
}

static long sys_print(uint64_t user_ptr, uint64_t max_len, uint64_t,
                      uint64_t, uint64_t, uint64_t)
{
    char buf[SYS_PRINT_MAX];
    size_t want = (size_t)max_len;
    if (want == 0 || want > SYS_PRINT_MAX)
        want = SYS_PRINT_MAX;
    if (copy_from_user(buf, (const void *)(uintptr_t)user_ptr, want) != 0)
        return EFAULT;
    buf[SYS_PRINT_MAX - 1] = 0;
    {
        size_t k;
        for (k = 0; k < want && k < SYS_PRINT_MAX - 1 && buf[k]; k++)
            vga_putchar((unsigned char)buf[k]);
    }
    return 0;
}

static void syscall_table_init(void)
{
    unsigned i;
    for (i = 0; i < 256u; i++)
        syscall_table[i] = 0;
    syscall_table[SYS_putchar] = sys_putchar;
    syscall_table[SYS_exit] = sys_exit;
    syscall_table[SYS_print] = sys_print;
}

void syscall_init(void)
{
    syscall_table_init();

    /*
     * MSRs for SYSCALL/SYSRET (64-bit):
     * SYSCALL: CS = STAR[47:32] (0x18 kcode64), SS = STAR[47:32]+8 (0x20)
     * SYSRETQ: SS = STAR[63:48]+8 must equal USER_SS (0x3B), CS = +16 => USER_CS (0x43)
     * => STAR[63:48] = 0x33 (0x33+8=0x3B, 0x33+16=0x43). Wrong 0x30 gives 0x38/0x40 -> #GP on return.
     */
    {
        uint64_t efer = rdmsr(MSR_EFER);
        wrmsr(MSR_EFER, efer | EFER_SCE);
        wrmsr(MSR_STAR, ((uint64_t)0x33u << 48) | ((uint64_t)0x18u << 32));
        wrmsr(MSR_LSTAR, (uint64_t)(uintptr_t)syscall_entry);
        wrmsr(MSR_FMASK, 1u << 9); /* clear IF on syscall entry; R11 holds user RFLAGS for SYSRET */
        printk("syscall MSRs: EFER.SCE LSTAR=%p STAR_hi=0x33 (SYSRET CS/SS) FMASK=IF\n",
               (void *)syscall_entry);
    }

    {
        uint64_t user_pml4 = vmm_create_user_address_space();
        size_t n = (size_t)(user_blob_end - user_blob_start);
        volatile unsigned char *blobp = (volatile unsigned char *)user_blob_start;

        if (n == 0) {
            printk("syscall_init: user_blob empty\n");
            for (;;)
                __asm__ volatile("cli; hlt");
        }
        if (!user_pml4) {
            printk("syscall_init: vmm_create_user_address_space failed\n");
            for (;;)
                __asm__ volatile("cli; hlt");
        }
        printk("user AS pml4=%llx blob first16=%02x%02x... n=%zu\n",
               (unsigned long long)user_pml4, blobp[0], blobp[1], n);
        if (syscall_install_user_as(user_pml4) != 0) {
            printk("syscall_init: install_user_as failed\n");
            for (;;)
                __asm__ volatile("cli; hlt");
        }
        syscall_initial_user_cr3 = user_pml4;
        printk("user AS installed -> syscall_initial_user_cr3=%llx\n",
               (unsigned long long)syscall_initial_user_cr3);
    }
    tss_set_rsp0(idle_task.kstack_top);
}

extern uint64_t last_user_rsp_syscall;

/* RCX/R11 for SYSRET are stored in BSS at syscall entry; C never overwrites those slots. */
static int canonical_user_rip(uint64_t rip)
{
    uint64_t hi = rip >> 47;
    if (hi == 0 || hi == 0x1FFFFu)
        return 1;
    return 0;
}

void syscall_before_sysret(uint64_t rip, uint64_t user_rsp, uint64_t rflags)
{
    /* IF cleared in asm before SYSRET; use %llx (always 64-bit); %lx can be wrong on some hosts */
    printk("sysret rip=%llx rsp=%llx rflags=%llx (IF off)\n",
           (unsigned long long)rip, (unsigned long long)user_rsp,
           (unsigned long long)(rflags & ~(1ull << 9)));
    printk("user rip=%p rsp=%p (pre-SYSRET)\n", (void *)(uintptr_t)rip,
           (void *)(uintptr_t)user_rsp);
    if (!canonical_user_rip(rip)) {
        printk("sysret: bad canonical RIP\n");
        for (;;)
            __asm__ volatile("cli; hlt");
    }
    if (rip < USER_BASE || rip >= USER_LIMIT) {
        printk("sysret: RIP outside user range\n");
        for (;;)
            __asm__ volatile("cli; hlt");
    }
    if (user_rsp < USER_BASE || user_rsp >= USER_LIMIT) {
        printk("sysret: RSP outside user range\n");
        for (;;)
            __asm__ volatile("cli; hlt");
    }
    if (user_rsp & 15ull) {
        printk("sysret: RSP not 16-byte aligned\n");
        for (;;)
            __asm__ volatile("cli; hlt");
    }
    /* Next opcodes at user RIP (%02x now implemented; dec always works) */
    {
        volatile uint8_t *u = (volatile uint8_t *)(uintptr_t)rip;
        printk("user bytes hex: %02x %02x %02x %02x\n", (unsigned)u[0],
               (unsigned)u[1], (unsigned)u[2], (unsigned)u[3]);
        printk("user bytes dec: %d %d %d %d\n", (int)u[0], (int)u[1], (int)u[2],
               (int)u[3]);
    }
}

void syscall_debug_stacks(void)
{
    printk("debug TSS.rsp0=%llx kstack_top=%llx task_cur=%llx usr_rsp(entry)=%llx\n",
           (unsigned long long)tss_get_rsp0(),
           (unsigned long long)idle_task.kstack_top,
           (unsigned long long)(uintptr_t)task_current,
           (unsigned long long)last_user_rsp_syscall);
}

/*
 * After syscall_entry pushes (RSP -> low): r15..rbx, r9,r8,r10, rdx,rsi,rdi, nr
 * [11]=rdi [10]=rsi [9]=rdx [8]=r10 [7]=r8 [6]=r9 [12]=nr
 */
uint64_t syscall_dispatch(uint64_t *frame)
{
    uint64_t nr = frame[12];
    syscall_fn_t fn;
    long ret;

    printk("syscall %llu\n", (unsigned long long)nr);

    if (nr >= 256u) {
        ret = ENOSYS;
        goto out;
    }
    fn = syscall_table[nr];
    if (!fn) {
        ret = ENOSYS;
        goto out;
    }
    ret = fn(frame[11], frame[10], frame[9], frame[8], frame[7], frame[6]);
out:
    return (uint64_t)ret;
}

void user_mode_jump(uint64_t rip, uint64_t rsp)
{
    /* IF must be 0 in user until IRQ entry is trusted (RSP0 + IDT[32] for PIT). */
    uint64_t rflags = __builtin_ia32_readeflags_u64() & ~(1ull << 9);
    tss_set_rsp0(idle_task.kstack_top);
    __asm__ volatile("cli" ::: "memory");
    __asm__ volatile(
        "movl %5, %%eax\n\t"
        "movw %%ax, %%ds\n\t"
        "movw %%ax, %%es\n\t"
        "movw %%ax, %%fs\n\t"
        "movw %%ax, %%gs\n\t"
        "push %0\n\t"
        "push %1\n\t"
        "push %2\n\t"
        "push %3\n\t"
        "push %4\n\t"
        "iretq\n\t"
        :
        : "i"(USER_SS), "r"(rsp), "r"(rflags), "i"(USER_CS), "r"(rip), "i"(USER_SS)
        : "eax", "memory");
}
