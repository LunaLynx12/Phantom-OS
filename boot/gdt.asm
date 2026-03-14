; GDT — first lgdt from 16-bit (entries 0..4 for PM + far jmp to 64).
; Entries 5–6 = 16-byte 64-bit TSS (patched in lm64_entry before ltr).
; 7–8 = user (STAR/SYSRET). Limit must cover all slots for later lgdt in lm64.
gdt_start:
    dq 0
    dq 0x00CF9A000000FFFF       ; 0x08 32-bit code
    dq 0x00CF92000000FFFF       ; 0x10 32-bit data
    dq 0x00209A0000000000       ; 0x18 64-bit code (L)
    dq 0x00CF92000000FFFF       ; 0x20 64-bit data
    dq 0                        ; 0x28 TSS low  (patched)
    dq 0                        ; 0x30 TSS high (patched)
    dq 0x00C0F2000000FFFF       ; 0x38 user data DPL3
    dq 0x0020FA0000000000       ; 0x40 user code DPL3
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd STAGE2_BASE + gdt_start

; 64-bit lgdt: limit + 64-bit base (high dword 0 for identity STAGE2)
gdt_descriptor_64:
    dw gdt_end - gdt_start - 1
    dd STAGE2_BASE + gdt_start
    dd 0
