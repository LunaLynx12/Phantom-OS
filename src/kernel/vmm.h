#ifndef VMM_H
#define VMM_H

#include <stdint.h>

#define PAGE_PRESENT   (1u << 0)
#define PAGE_WRITABLE  (1u << 1)
#define PAGE_USER      (1u << 2)
#define PAGE_HUGE      (1u << 7) /* PD: 2 MiB */

void vmm_init(void);
uintptr_t vmm_kernel_cr3(void);
/* New PML4: same PML4[0] as kernel (full live lower map); hi half copied. 0 on failure. */
uint64_t vmm_create_user_address_space(void);
int  vmm_map(uintptr_t virt, uintptr_t phys, uint64_t flags);
int  vmm_map_at(uintptr_t pml4_phys, uint64_t virt, uint64_t phys, uint64_t flags);
void vmm_unmap(uintptr_t virt);
uint64_t vmm_pte_lookup(uintptr_t virt);
/* Page-table walk using pml4_phys only (no CR3 switch). For “under user CR3” checks. */
uint64_t vmm_pte_lookup_at(uintptr_t pml4_phys, uintptr_t virt);

#endif
