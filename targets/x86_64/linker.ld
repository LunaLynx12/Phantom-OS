ENTRY(_start)

SECTIONS
{
    /* Kernel linked to run at 1 MiB (bootloader loads binary here) */
    . = 0x100000;

    .text : ALIGN(4K) {
        *(.text .text.*)
    }

    .rodata : ALIGN(4K) {
        *(.rodata .rodata.*)
    }

    .data : ALIGN(4K) {
        *(.data .data.*)
    }

    .bss : ALIGN(4K) {
        *(COMMON)
        *(.bss .bss.*)
    }

    PROVIDE(_kernel_end = .);

    /DISCARD/ : {
        *(.eh_frame*)
        *(.note*)
    }
}
