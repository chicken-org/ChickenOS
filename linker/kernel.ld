/*
 * File      : linker/kernel.ld
 * Usage     : Kernel memory layout at 1 MiB; exports kernel bounds and constructors.
 * Copyright : Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */

ENTRY(_start)

/* Separate segments so no loadable segment is both writable and executable. */
PHDRS
{
    text   PT_LOAD FLAGS(5); /* R X */
    rodata PT_LOAD FLAGS(4); /* R   */
    data   PT_LOAD FLAGS(6); /* RW  */
}

SECTIONS
{
    . = 0x100000; /* 1 MiB: above BIOS data, VGA memory and option ROMs */
    __kernel_start = .;

    /* GRUB only scans the first 32 KiB of the file for this header. */
    .multiboot2 : ALIGN(8) { KEEP(*(.multiboot2)) } :text
    .text   : ALIGN(4K) { *(.text .text.*) } :text
    .rodata : ALIGN(4K) { *(.rodata .rodata.*) } :rodata

    .init_array : ALIGN(8) {
        __init_array_start = .;
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
        KEEP(*(.init_array .ctors))
        __init_array_end = .;
    } :rodata

    .data : ALIGN(4K) { *(.data .data.*) } :data

    .bss : ALIGN(4K) {
        *(COMMON)
        *(.bss .bss.*)
    } :data

    . = ALIGN(4K);
    __kernel_end = .;

    /DISCARD/ : { *(.eh_frame) *(.comment) *(.note .note.*) }
}
