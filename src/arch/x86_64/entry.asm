; ============================================================================
; File      : src/arch/x86_64/entry.asm
; Usage     : 64-bit Limine entry: switches to the kernel stack and starts C++.
; Copyright : Copyright (c) 2026 ChickenOS Project.
; SPDX-License-Identifier: Apache-2.0
; ============================================================================

KERNEL_STACK_SIZE equ 16384
STACK_GUARD_SIZE  equ 4096          ; one page, left unmapped by our own tables

global _start
global kernel_stack_guard           ; the page under the stack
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

; Page aligned, so the guard shares its page with nothing. The stack starts
; right above it and is a whole number of pages.
section .bss align=4096
alignb 4096
kernel_stack_guard:
    resb STACK_GUARD_SIZE
kernel_stack_bottom:
    resb KERNEL_STACK_SIZE
kernel_stack_top:
