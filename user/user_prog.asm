; Minimal ring-3: SYS_putchar(rdi), no memory loads, no LEA/strings.
; Linked as flat binary at VA 0x2000000.
BITS 64
org 0

user_entry:
    xor rax, rax
    xor rbx, rbx
    xor rcx, rcx
    xor rdx, rdx
    xor rsi, rsi
    xor r8, r8
    xor r9, r9
    xor r10, r10
    xor r12, r12
    xor r13, r13
    xor r14, r14
    xor r15, r15
    ; SYS_putchar: RAX=0, RDI = byte
    mov rax, 0
    mov rdi, 'U'
    syscall
    mov rax, 0
    mov rdi, 10
    syscall
hang:
    jmp hang
