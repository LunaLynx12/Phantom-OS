#ifndef PMM_H
#define PMM_H

#include <stdint.h>

#define PMM_FRAME_SIZE   4096u
#define PMM_RAM_START    (1u << 20)   /* 1 MiB */
#define PMM_RAM_END      (128u << 20) /* 128 MiB */
#define PMM_NFRAMES      ((PMM_RAM_END - 0u) / PMM_FRAME_SIZE) /* 32768 */

void  pmm_init(void);
void *pmm_alloc_frame(void);
void  pmm_free_frame(void *phys);

#endif
