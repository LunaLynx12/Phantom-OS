#ifndef KMALLOC_H
#define KMALLOC_H

#include <stddef.h>

#define KMALLOC_HEAP_START  0x1000000u
#define KMALLOC_HEAP_SIZE   (16u << 20) /* 16 MiB */

void  kmalloc_init(void);
void *kmalloc(size_t size);
void  kfree(void *ptr); /* bump allocator: no-op */

#endif
