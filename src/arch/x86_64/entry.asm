; ============================================================================
; File      : src/arch/x86_64/entry.asm
; Usage     : 64-bit Limine entry: switches to the kernel stack and starts C++.
; Copyright : Copyright (c) 2026 ChickenOS Project.
; SPDX-License-Identifier: Apache-2.0
; ============================================================================

KERNEL_STACK_SIZE equ 16384

global _start
global kernel_stack_bottom          ; bounds used by the backtracer
global kernel_stack_top
extern cxx_run_global_constructors
extern kernel_main

section .text
bits 64
_start:
    cli                             ; already clear per protocol; be explicit
    cld
    lea rsp, [rel kernel_stack_top] ; leave the loader's reclaimable stack
    xor rbp, rbp                    ; terminates the frame-pointer chain
    call cxx_run_global_constructors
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
