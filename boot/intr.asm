; Unified interrupt/exception entry: save GPRs, C dispatch, restore, iretq
BITS 64
section .text

extern interrupt_dispatch

%macro INTR_NOERR 1
global isr%1
isr%1:
    push qword 0
    push qword %1
    jmp intr_common
%endmacro

%macro INTR_ERR 1
global isr%1
isr%1:
    push qword %1
    jmp intr_common
%endmacro

%macro INTR_IRQ 2
global irq%1
irq%1:
    push qword 0
    push qword (32 + %2)
    jmp intr_common
%endmacro

INTR_NOERR 0
INTR_NOERR 1
INTR_NOERR 2
INTR_NOERR 3
INTR_NOERR 4
INTR_NOERR 5
INTR_NOERR 6
INTR_NOERR 7
; Vec 8 = #DF (CPU pushes errcode). If IRQ0 ever hits here (PIC not remapped), frame is wrong.
INTR_ERR   8
INTR_NOERR 9
INTR_ERR   10
INTR_ERR   11
INTR_ERR   12
INTR_ERR   13
INTR_ERR   14
INTR_NOERR 15
INTR_NOERR 16
INTR_ERR   17
INTR_NOERR 18
INTR_NOERR 19
INTR_NOERR 20
INTR_NOERR 21
INTR_NOERR 22
INTR_NOERR 23
INTR_NOERR 24
INTR_NOERR 25
INTR_NOERR 26
INTR_NOERR 27
INTR_NOERR 28
INTR_NOERR 29
INTR_ERR   30
INTR_NOERR 31

; IRQ0 -> irq0_entry.asm (hardware frame only). irq1..irq15 unchanged.
INTR_IRQ 1, 1
INTR_IRQ 2, 2
INTR_IRQ 3, 3
INTR_IRQ 4, 4
INTR_IRQ 5, 5
INTR_IRQ 6, 6
INTR_IRQ 7, 7
INTR_IRQ 8, 8
INTR_IRQ 9, 9
INTR_IRQ 10, 10
INTR_IRQ 11, 11
INTR_IRQ 12, 12
INTR_IRQ 13, 13
INTR_IRQ 14, 14
INTR_IRQ 15, 15

; Vectors 48..255 (table[0]=irq0_entry, [1..15]=irq1..15 for vec 32-47)
%assign __hv 48
%rep 208
INTR_NOERR __hv
%assign __hv __hv+1
%endrep

section .rodata
extern irq0_entry
; idt_init: gates 32..255 => 224 dq (irq0_entry + irq1..15 + isr48..255)
global idt_hi_isr_table
idt_hi_isr_table:
    dq irq0_entry
%assign __irq 1
%rep 15
    dq irq%+__irq
%assign __irq __irq+1
%endrep
%assign __hv 48
%rep 208
    dq isr%+__hv
%assign __hv __hv+1
%endrep

section .text
intr_common:
    cld
    push r15
    push r14
    push r13
    push r12
    push rbp
    push rbx
    push r11
    push r10
    push r9
    push r8
    push rdi
    push rsi
    push rdx
    push rcx
    push rax
    mov rdi, rsp
    call interrupt_dispatch
    pop rax
    pop rcx
    pop rdx
    pop rsi
    pop rdi
    pop r8
    pop r9
    pop r10
    pop r11
    pop rbx
    pop rbp
    pop r12
    pop r13
    pop r14
    pop r15
    add rsp, 16
    iretq
