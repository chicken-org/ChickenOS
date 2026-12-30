/*
 * File      : linker/kernel.ld
 * Usage     : Higher-half kernel layout for Limine; exports section bounds.
 * Copyright : Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */

OUTPUT_FORMAT(elf64-x86-64)
ENTRY(_start)

/* One segment per permission set, so Limine can map W^X. */
PHDRS
{
    limine_requests PT_LOAD FLAGS(6); /* RW: the loader writes responses */
    text            PT_LOAD FLAGS(5); /* R X */
    rodata          PT_LOAD FLAGS(4); /* R   */
    data            PT_LOAD FLAGS(6); /* RW  */
}

SECTIONS
{
    . = 0xffffffff80000000; /* top 2 GiB, as -mcmodel=kernel assumes */
    __kernel_start = .;

    .limine_requests : ALIGN(4K) {
        __requests_start = .;
        KEEP(*(.limine_requests_start))
        KEEP(*(.limine_requests))
        KEEP(*(.limine_requests_end))
        . = ALIGN(4K);
        __requests_end = .;
    } :limine_requests

    .text : ALIGN(4K) {
        __text_start = .;
        *(.text .text.*)
        . = ALIGN(4K);
        __text_end = .;
    } :text

    .rodata : ALIGN(4K) {
        __rodata_start = .;
        *(.rodata .rodata.*) *(.data.rel.ro .data.rel.ro.*)
    } :rodata

    .init_array : ALIGN(8) {
        __init_array_start = .;
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
        KEEP(*(.init_array .ctors))
        __init_array_end = .;
        . = ALIGN(4K);
        __rodata_end = .; /* covers init_array too */
    } :rodata

    .data : ALIGN(4K) {
        __data_start = .; /* data and bss share their permissions */
        *(.data .data.*)
    } :data

    .bss : ALIGN(4K) {
        *(COMMON)
        *(.bss .bss.*)
    } :data

    . = ALIGN(4K);
    __kernel_end = .;

    /DISCARD/ : { *(.eh_frame) *(.comment) *(.note .note.*) }
}
