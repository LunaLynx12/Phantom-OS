; MBR @ 0x7C00 — stack MUST NOT be in boot sector (INT 13h clobbers it)
BITS 16
org 0x7C00

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x9FC0
    mov [boot_drive], dl

    mov ah, 0x0E
    mov al, 'S'
    mov bh, 0
    int 0x10

    mov word  [dap + 2], STAGE2_RESERVED_SECTORS
    mov word  [dap + 4], 0
    mov word  [dap + 6], 0x1000
    mov dword [dap + 8], 1
    mov dword [dap + 12], 0
    mov si, dap
    mov ah, 0x42
    mov dl, [boot_drive]
    int 0x13
    jc disk_err

    mov dl, [boot_drive]
    jmp 0x1000:0x0000

disk_err:
    mov ah, 0x0E
    mov al, 'D'
    mov bh, 0
    int 0x10
halt:
    cli
    hlt
    jmp halt

boot_drive: db 0
dap:
    db 0x10, 0
    dw STAGE2_RESERVED_SECTORS
    dw 0
    dw 0x1000
    dd 1
    dd 0

times 510 - ($ - $$) db 0
dw 0xAA55
