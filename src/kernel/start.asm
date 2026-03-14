BITS 64
global _start
extern kernel_main

section .text
_start:
    and rsp, 0xFFFFFFFFFFFFFFF0
    call kernel_main
.cli_loop:
    cli
    hlt
    jmp .cli_loop
