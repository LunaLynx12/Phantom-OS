#ifndef INTR_H
#define INTR_H

#include <stdint.h>

/*
 * RSP -> rax (last pushed) .. r15; then vector, error_code; CPU: rip, cs, rflags.
 */
struct intr_frame {
    uint64_t rax, rcx, rdx, rsi, rdi, r8, r9, r10, r11;
    uint64_t rbx, rbp, r12, r13, r14, r15;
    uint64_t vector;
    uint64_t error_code;
    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
} __attribute__((packed));

void interrupt_dispatch(struct intr_frame *frame);

#endif
