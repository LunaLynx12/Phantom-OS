/*
 * Safe user memory copy: validate each page (range, PTE P|U, copy_to_user also W)
 * before touching user VA. No #PF recovery.
 */
#include "kernel/uaccess.h"
#include "kernel/pmm.h"
#include "kernel/vmm.h"
#include "kernel/printk.h"
#include <stddef.h>
#include <stdint.h>

#define NEED_USER (PAGE_PRESENT | PAGE_USER)
#define NEED_RWU  (PAGE_PRESENT | PAGE_USER | PAGE_WRITABLE)

static int validate_user_page(uintptr_t page_va, uint64_t need_flags, const char *which)
{
    uint64_t pte;

    if (page_va < USER_BASE || page_va >= USER_LIMIT) {
        printk("%s fault addr=%lx\n", which, (unsigned long)page_va);
        return -EFAULT;
    }
    pte = vmm_pte_lookup(page_va);
    if (!pte || (pte & need_flags) != need_flags) {
        printk("%s fault addr=%lx pte=%llx\n", which, (unsigned long)page_va,
               (unsigned long long)pte);
        return -EFAULT;
    }
    return 0;
}

static void bcopy(const void *s, void *d, size_t n)
{
    const uint8_t *a = (const uint8_t *)s;
    uint8_t *b = (uint8_t *)d;
    size_t i;
    for (i = 0; i < n; i++)
        b[i] = a[i];
}

int copy_from_user(void *dst, const void *user_src, size_t n)
{
    uintptr_t u = (uintptr_t)user_src;
    uint8_t *d = (uint8_t *)dst;

    if (n == 0)
        return 0;
    if (u < USER_BASE || u >= USER_LIMIT || n > USER_LIMIT - USER_BASE ||
        u + n < u || u + n > USER_LIMIT) {
        printk("copy_from_user fault addr=%lx\n", (unsigned long)u);
        return -EFAULT;
    }
    while (n > 0) {
        uintptr_t page = u & ~(uintptr_t)0xFFFu;
        size_t chunk = (size_t)(page + PMM_FRAME_SIZE - u);
        if (chunk > n)
            chunk = n;
        if (validate_user_page(page, NEED_USER, "copy_from_user") != 0)
            return -EFAULT;
        bcopy((const void *)u, d, chunk);
        u += chunk;
        d += chunk;
        n -= chunk;
    }
    return 0;
}

int copy_to_user(void *user_dst, const void *src, size_t n)
{
    uintptr_t u = (uintptr_t)user_dst;
    const uint8_t *s = (const uint8_t *)src;

    if (n == 0)
        return 0;
    if (u < USER_BASE || u >= USER_LIMIT || n > USER_LIMIT - USER_BASE ||
        u + n < u || u + n > USER_LIMIT) {
        printk("copy_to_user fault addr=%lx\n", (unsigned long)u);
        return -EFAULT;
    }
    while (n > 0) {
        uintptr_t page = u & ~(uintptr_t)0xFFFu;
        size_t chunk = (size_t)(page + PMM_FRAME_SIZE - u);
        if (chunk > n)
            chunk = n;
        if (validate_user_page(page, NEED_RWU, "copy_to_user") != 0)
            return -EFAULT;
        bcopy(s, (void *)u, chunk);
        u += chunk;
        s += chunk;
        n -= chunk;
    }
    return 0;
}
