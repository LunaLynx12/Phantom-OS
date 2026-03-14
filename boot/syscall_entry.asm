; Linux x86_64 syscall ABI: RAX=nr, RDI,RSI,RDX,R10,R8,R9 = args.
; Frame at RSP after pad+push: [0]=r15 .. [6]=r9 [7]=r8 [8]=r10 [9]=rdx [10]=rsi [11]=rdi [12]=nr
BITS 64
section .bss
align 8
user_rsp_save:          resq 1
tmp_rax_save:           resq 1
save_user_rip:          resq 1
save_user_rflags:       resq 1
last_user_rsp_syscall:  resq 1
global bootstrap_kstack_cache
bootstrap_kstack_cache: resq 1

section .text
global syscall_entry
global last_user_rsp_syscall
extern syscall_dispatch
extern syscall_before_sysret
extern task_current

syscall_entry:
    mov [rel save_user_rip], rcx
    mov [rel save_user_rflags], r11
    mov [rel tmp_rax_save], rax
    mov [rel user_rsp_save], rsp
    mov [rel last_user_rsp_syscall], rsp

    mov rax, [rel task_current]
    test rax, rax
    jz .fb
    mov rax, [rax]
    cmp rax, 0x10000
    jb .fb
    test al, 15
    jnz .fb
    mov rsp, rax
    jmp .go
.fb:
    mov rsp, [rel bootstrap_kstack_cache]
    jmp .go
.go:
    sub rsp, 8                      ; 16-align before CALL (13 pushes follow)
    push qword [rel tmp_rax_save]   ; nr
    push rdi
    push rsi
    push rdx
    push r10
    push r8
    push r9
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15
    mov rdi, rsp
    call syscall_dispatch
    mov [rel tmp_rax_save], rax
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
    pop r9
    pop r8
    pop r10
    pop rdx
    pop rsi
    pop rdi
    add rsp, 8                      ; skip saved nr
    add rsp, 8                      ; alignment pad
    cmp qword [rel user_rsp_save], 0x10000
    jb bad_usrsp
    mov rcx, [rel save_user_rip]
    mov r11, [rel save_user_rflags]
    mov rdi, rcx
    mov rsi, [rel user_rsp_save]
    mov rdx, r11
    call syscall_before_sysret
    mov rax, [rel tmp_rax_save]
    mov rcx, [rel save_user_rip]
    mov r11, [rel save_user_rflags]
    mov rsp, [rel user_rsp_save]
    and r11, 0xFFFFFFFFFFFFFDFF     ; IF=0: no maskable IRQ in user until path vetted
    cli                             ; kernel IF off (SYSRET still uses R11 for user RFLAGS)
    db 0x48, 0x0F, 0x07             ; sysretq
bad_usrsp:
    mov rsp, [rel bootstrap_kstack_cache]
    cli
    hlt
