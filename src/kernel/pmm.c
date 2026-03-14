/*
 * Physical memory bitmap: 1 bit = one 4 KiB frame.
 * Covers 0 .. 128 MiB. Frames before 2 MiB reserved (below 1 MiB + kernel / PMM).
 */
#include "kernel/pmm.h"
#include <stddef.h>
#include <stdint.h>

/* 32768 frames -> 4096 bytes */
#define BITMAP_BYTES ((PMM_NFRAMES + 7) / 8)

/* 16-byte align: GCC -O2 may emit movaps when clearing this array */
static uint8_t pmm_bitmap[BITMAP_BYTES] __attribute__((aligned(16)));

/* At least 2 MiB + every frame through end of kernel (avoid alloc inside .text/.bss) */
#define RESERVED_BASE ((2u << 20) / PMM_FRAME_SIZE)

extern char _kernel_end[];

static void frame_set_used(unsigned f)
{
    pmm_bitmap[f / 8] |= (uint8_t)(1u << (f % 8));
}

static void frame_set_free(unsigned f)
{
    pmm_bitmap[f / 8] &= (uint8_t)~(1u << (f % 8));
}

static int frame_is_free(unsigned f)
{
    return (pmm_bitmap[f / 8] & (1u << (f % 8))) == 0;
}

void pmm_init(void)
{
    unsigned i;
    unsigned last = RESERVED_BASE;
    unsigned kend = (unsigned)(((uintptr_t)_kernel_end + PMM_FRAME_SIZE - 1) / PMM_FRAME_SIZE);
    if (kend > last)
        last = kend;
    if (last > PMM_NFRAMES)
        last = PMM_NFRAMES;
    for (i = 0; i < BITMAP_BYTES; i++)
        pmm_bitmap[i] = 0;
    for (i = 0; i < last; i++)
        frame_set_used(i);
}

void *pmm_alloc_frame(void)
{
    unsigned f, b;
    for (f = 0; f < PMM_NFRAMES; f++) {
        b = f / 8;
        if (pmm_bitmap[b] == 0xFF)
            continue;
        if (frame_is_free(f)) {
            frame_set_used(f);
            return (void *)(uintptr_t)(f * PMM_FRAME_SIZE);
        }
    }
    return NULL;
}

void pmm_free_frame(void *phys)
{
    uintptr_t p = (uintptr_t)phys;
    if (p % PMM_FRAME_SIZE != 0)
        return;
    if (p >= PMM_RAM_END)
        return;
    unsigned f = (unsigned)(p / PMM_FRAME_SIZE);
    unsigned r = RESERVED_BASE;
    unsigned kend = (unsigned)(((uintptr_t)_kernel_end + PMM_FRAME_SIZE - 1) / PMM_FRAME_SIZE);
    if (kend > r)
        r = kend;
    if (f < r)
        return;
    frame_set_free(f);
}
