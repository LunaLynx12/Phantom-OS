#ifndef SYSCALL_H
#define SYSCALL_H

#include <stdint.h>

#define USER_CS   0x43u
#define USER_SS   0x3Bu
#define USER_ENTRY_VA    0x2000000ull
#define USER_STACK_TOP   0x2020000ull /* initial RSP; grows down into pages below */
#define USER_STACK_VA    USER_STACK_TOP
/* Four 4K pages directly under TOP: pushes from TOP land in 0x201F000..0x201FFFF first */
#define USER_STACK_PAGES_BASE 0x201C000ull
#define USER_STACK_NUM_PAGES  4u

/* Syscall numbers (Linux-style small ids for hobby OS) */
#define SYS_putchar   0
#define SYS_exit      1
#define SYS_print     2 /* RDI=user str, RSI=max len (cap 128) */

#define ENOSYS (-38)

typedef long (*syscall_fn_t)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                             uint64_t);

void syscall_init(void);
void syscall_debug_stacks(void);
void user_mode_jump(uint64_t rip, uint64_t rsp);
/* PML4 for first user process; load CR3 before iretq */
extern uint64_t syscall_initial_user_cr3;
int syscall_install_user_as(uint64_t pml4_phys);

#endif
