; Stage2 @ phys 0x10000; CS=0x1000, IP=0. ORG 0 => DS=CS => EA = 0x10000+off.
STAGE2_BASE equ 0x10000

%define GDT_CODE32 0x08
%define GDT_DATA32 0x10
%define GDT_CODE64 0x18

BITS 16
org 0

stage2_entry:
    cli
    mov ax, cs
    mov ds, ax
    mov ss, ax
    mov sp, 0x9000

    xor ax, ax
    mov es, ax

    mov [boot_drive], dl

    in al, 0x92
    or al, 2
    out 0x92, al

    mov word  [dap_k + 2], KERNEL_SECTORS
    mov word  [dap_k + 4], 0
    mov word  [dap_k + 6], 0x8000
    mov dword [dap_k + 8], KERNEL_LBA
    mov dword [dap_k + 12], 0
    mov si, dap_k
    mov ah, 0x42
    mov dl, [boot_drive]
    int 0x13
    jc disk_fail

    xor ax, ax
    mov es, ax
    mov di, 0x7000
    mov cx, (0xB000 - 0x7000) / 2   ; clear through PD[31] @ 0x90F8 + 8
    xor ax, ax
    rep stosw

    ; PML4[0] -> PDPT @ 0x8000  (P|W)
    mov dword [es:0x7000], 0x8003
    mov dword [es:0x7004], 0
    ; PDPT[0] -> PD @ 0x9000
    mov dword [es:0x8000], 0x9003
    mov dword [es:0x8004], 0

    ; PD @ 0x9000: 32 x 2 MiB huge pages, identity map 0 .. 64 MiB
    ; PD[0..15]  : VA 0 .. 32 MiB   kernel only  P|RW|PS     (0x83)
    ; PD[16..31] : VA 32 .. 64 MiB  user+super   P|RW|U|PS   (0x87)
    ; PD[16] must be 0x02000087 (PA 0x2000000 | 0x87)
    mov di, 0x9000
    xor bx, bx                    ; bx = PD index 0 .. 15
.kernel_pd:
    movzx eax, bx
    shl eax, 21
    or al, 0x83
    mov dword [es:di], eax
    xor ax, ax
    mov word [es:di+4], ax
    mov word [es:di+6], ax
    add di, 8
    inc bx
    cmp bx, 16
    jb .kernel_pd

    mov bx, 16                    ; bx = PD index 16 .. 31
.user_pd:
    movzx eax, bx
    shl eax, 21
    or al, 0x87
    mov dword [es:di], eax
    xor ax, ax
    mov word [es:di+4], ax
    mov word [es:di+6], ax
    add di, 8
    inc bx
    cmp bx, 32
    jb .user_pd

    mov ax, cs
    mov ds, ax
    lgdt [gdt_descriptor]           ; full table; lm64 will patch TSS + ltr after IA-32e

    mov eax, cr0
    or eax, 1
    mov cr0, eax
    ; 16-bit far jmp defaults to ptr16:16 -> EIP=low 16 bits only -> linear 0x0099 = crash.
    db 0x66, 0xEA
    dd STAGE2_BASE + pm32_entry
    dw GDT_CODE32

BITS 32
pm32_entry:
    mov ax, GDT_DATA32
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x0009F000

    mov eax, cr4
    or eax, 1 << 5
    mov cr4, eax
    mov eax, 0x7000
    mov cr3, eax

    mov ecx, 0xC0000080
    rdmsr
    or eax, 1 << 8
    xor edx, edx
    wrmsr

    mov eax, cr0
    or eax, 1 << 31
    mov cr0, eax
    jmp .flush
.flush:
    cld
    mov esi, 0x80000
    mov edi, 0x100000
    mov ecx, (KERNEL_SECTORS * 512) / 4
    rep movsd

    ; 32-bit far jmp: offset must be linear address of 64-bit entry
    db 0xEA
    dd STAGE2_BASE + lm64_entry
    dw GDT_CODE64

BITS 64
; Minimal handler so any exception halts instead of triple-fault (IDT base was 0).
align 16
isr_stub_boot:
    cli
.isr_hang:
    hlt
    jmp .isr_hang

; Writable GDT for ltr (busy bit write). 0x6800 inside identity-mapped low RAM.
GDT_COPY_PHYS equ 0x6800

lm64_entry:
    cli
    mov ax, 0x20
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov rsp, 0x0009F000

    mov rdi, STAGE2_BASE + idt_boot
    mov rbx, STAGE2_BASE + isr_stub_boot
    mov ecx, 256
.fill_idt:
    mov [rdi], bx
    mov word [rdi + 2], 0x18
    mov byte [rdi + 4], 0
    mov byte [rdi + 5], 0x8E
    mov rax, rbx
    shr rax, 16
    mov [rdi + 6], ax
    shr rax, 16
    mov [rdi + 8], eax
    mov dword [rdi + 12], 0
    add rdi, 16
    dec ecx
    jnz .fill_idt

    ; lidt: bytes [0:2]=limit [2:10]=base64 (push order would invert — use explicit)
    sub rsp, 16
    mov word [rsp], 256 * 16 - 1
    mov rax, STAGE2_BASE + idt_boot
    mov [rsp + 2], rax
    lidt [rsp]
    add rsp, 10

    mov rdi, STAGE2_BASE + tss_boot
    mov ecx, 104 / 4
    xor eax, eax
    rep stosd
    mov qword [STAGE2_BASE + tss_boot + 4], 0x0009F000
    mov word [STAGE2_BASE + tss_boot + 102], 104

    mov rsi, STAGE2_BASE + gdt_start
    mov rdi, GDT_COPY_PHYS
    mov ecx, 88 / 4
    rep movsd
    mov rax, STAGE2_BASE + tss_boot
    mov rdi, GDT_COPY_PHYS + 40
    mov word [rdi], 103
    mov [rdi + 2], ax
    shr rax, 16
    mov [rdi + 4], al
    mov [rdi + 7], ah
    mov rax, STAGE2_BASE + tss_boot
    shr rax, 32
    mov [rdi + 8], eax
    mov dword [rdi + 12], 0
    mov byte [rdi + 5], 0x89
    mov byte [rdi + 6], 0

    sub rsp, 16
    mov word [rsp], gdt_end - gdt_start - 1
    mov rax, GDT_COPY_PHYS
    mov [rsp + 2], rax
    lgdt [rsp]
    add rsp, 10

    sub rsp, 16
    mov word [rsp], 256 * 16 - 1
    mov rax, STAGE2_BASE + idt_boot
    mov [rsp + 2], rax
    lidt [rsp]
    add rsp, 10

    mov ax, 0x28
    ltr ax

    mov rax, 0x100000
    jmp rax

disk_fail:
    mov ax, cs
    mov ds, ax
    mov si, .msg
    mov ah, 0x0E
    mov bh, 0
.loop:
    lodsb
    test al, al
    jz .halt
    int 0x10
    jmp .loop
.halt:
    cli
    hlt
    jmp .halt
.msg: db "E", 0

boot_drive: db 0
dap_k:
    db 0x10, 0
    dw KERNEL_SECTORS
    dw 0
    dw 0x8000
    dd KERNEL_LBA
    dd 0

%include "gdt.asm"

align 16
tss_boot: times 104 db 0

align 16
idt_boot: times (256 * 16) db 0

align 8
idtr_boot:
    dw 256 * 16 - 1
    dd STAGE2_BASE + idt_boot
    dd 0
