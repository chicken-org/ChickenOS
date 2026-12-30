; ============================================================================
; File      : src/arch/x86_64/long_mode.asm
; Usage     : First 64-bit code: sets the kernel stack and calls kernel_main.
; Copyright : Copyright (c) 2026 ChickenOS Project. All rights reserved.
; ============================================================================

KERNEL_STACK_SIZE equ 16384

global long_mode_entry
extern boot_magic
extern boot_mbi
extern cxx_run_global_constructors
extern kernel_main

section .text
bits 64
long_mode_entry:
    mov ax, 0x10                    ; data selector
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    mov rsp, kernel_stack_top       ; 16-byte aligned, as System V requires
    xor rbp, rbp                    ; terminates stack traces

    call cxx_run_global_constructors

    mov edi, [rel boot_magic]       ; arg 1 (zero-extends into RDI)
    mov esi, [rel boot_mbi]         ; arg 2
    call kernel_main

.hang:                              ; kernel_main must never return
    cli
    hlt
    jmp .hang

section .bss
alignb 16
kernel_stack_bottom:
    resb KERNEL_STACK_SIZE
kernel_stack_top:
