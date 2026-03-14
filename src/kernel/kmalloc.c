/*
 * Bump heap: [KMALLOC_HEAP_START, KMALLOC_HEAP_START + KMALLOC_HEAP_SIZE).
 * Lazy map: PMM frame + vmm_map per new page.
 */
#include "kernel/kmalloc.h"
#include "kernel/pmm.h"
#include "kernel/vmm.h"
#include <stdint.h>

static uintptr_t bump;
static uintptr_t mapped_until; /* first unmapped VA at/below bump */

static uintptr_t align_up(uintptr_t x, uintptr_t a)
{
    return (x + a - 1u) & ~(a - 1u);
}

void kmalloc_init(void)
{
    bump = KMALLOC_HEAP_START;
    mapped_until = KMALLOC_HEAP_START;
}

static int map_range(uintptr_t from, uintptr_t to)
{
    uintptr_t v;
    for (v = from; v < to; v += PMM_FRAME_SIZE) {
        void *f = pmm_alloc_frame();
        if (!f)
            return -1;
        if (vmm_map(v, (uint64_t)(uintptr_t)f,
                     PAGE_PRESENT | PAGE_WRITABLE) != 0)
            return -1;
    }
    return 0;
}

void *kmalloc(size_t size)
{
    uintptr_t p, need, new_bump, page_end;

    if (size == 0)
        return (void *)bump;

    need = align_up((uintptr_t)size, 16u);
    p = align_up(bump, 16u);
    new_bump = p + need;
    if (new_bump > KMALLOC_HEAP_START + KMALLOC_HEAP_SIZE)
        return NULL;

    page_end = align_up(new_bump, (uintptr_t)PMM_FRAME_SIZE);
    if (page_end > mapped_until) {
        if (map_range(mapped_until, page_end) != 0)
            return NULL;
        mapped_until = page_end;
    }

    bump = new_bump;
    return (void *)p;
}

void kfree(void *ptr)
{
    (void)ptr;
}
