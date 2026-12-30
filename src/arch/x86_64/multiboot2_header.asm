; ============================================================================
; File      : src/arch/x86_64/multiboot2_header.asm
; Usage     : Multiboot2 header read by GRUB; requests a linear framebuffer.
; Copyright : Copyright (c) 2026 ChickenOS Project. All rights reserved.
; ============================================================================

MB2_MAGIC   equ 0xE85250D6          ; fixed by the Multiboot2 specification
MB2_ARCH    equ 0                   ; 0 = i386 32-bit protected mode entry
MB2_LENGTH  equ header_end - header_start

section .multiboot2 alloc noexec nowrite align=8
header_start:
    dd MB2_MAGIC
    dd MB2_ARCH
    dd MB2_LENGTH
    ; all four fields must sum to zero modulo 2^32
    dd 0x100000000 - (MB2_MAGIC + MB2_ARCH + MB2_LENGTH)

    align 8                         ; every tag starts on an 8-byte boundary
    dw 5                            ; tag type: framebuffer request
    dw 0                            ; flags: required
    dd 20                           ; tag size
    dd 1024                         ; width
    dd 768                          ; height
    dd 32                           ; bits per pixel

    align 8
    dw 0                            ; end tag
    dw 0
    dd 8
header_end:
