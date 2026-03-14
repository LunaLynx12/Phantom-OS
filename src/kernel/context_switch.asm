; void context_switch(uint64_t *old_rsp, uint64_t new_rsp, uint64_t new_cr3);
; RDI = old_rsp, RSI = new_rsp, RDX = new_cr3 (physical, low 12 ignored)
BITS 64
section .text
global context_switch

context_switch:
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15
    mov [rdi], rsp
    mov rax, rdx
    and rax, 0xFFFFFFFFFFFFF000
    mov cr3, rax
    mov rsp, rsi
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
    ret
