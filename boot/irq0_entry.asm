; Minimal IRQ0 (vector 32) entry: hardware already on RSP0; frame = RIP,CS,RFLAGS,RSP,SS
; No synthetic vector/err pushes — iretq sees hardware layout unchanged below saved GPRs.
; swapgs omitted (no MSR_KERNEL_GS_BASE); add when using per-CPU GS like Linux.
BITS 64
section .text
global irq0_entry
extern irq0_handler

irq0_entry:
    cld
    push rax
    push rcx
    push rdx
    push rbx
    push rbp
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    mov rdi, rsp
    call irq0_handler
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    pop rdx
    pop rcx
    pop rax
    iretq
