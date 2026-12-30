; ============================================================================
; File      : src/arch/x86_64/isr_stubs.asm
; Usage     : Entry stubs for exceptions 0-31 and IRQ 0-15 (vectors 32-47).
; Copyright : Copyright (c) 2026 ChickenOS Project.
; SPDX-License-Identifier: Apache-2.0
; ============================================================================

global isr_stub_table
extern interrupt_dispatch

; Vectors 8,10-14,17,21,29,30 get an error code from the CPU. All others push
; a dummy 0 so that InterruptFrame has one layout.
%define HAS_ERROR_CODE(v) (v == 8 || (v >= 10 && v <= 14) || v == 17 || v == 21 || v == 29 || v == 30)

section .text
bits 64

%assign v 0
%rep 48
isr_stub_ %+ v:
%if HAS_ERROR_CODE(v) == 0
    push qword 0
%endif
    push qword v
    jmp isr_common
%assign v v + 1
%endrep

isr_common:
    ; Push order is the reverse of the field order in InterruptFrame
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15

    cld                             ; the ABI requires DF=0 in C++ code
    mov rdi, rsp                    ; InterruptFrame*; RSP is 16-byte aligned
    call interrupt_dispatch

    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax
    add rsp, 16                     ; drop vector and error code
    iretq

section .rodata
align 8
isr_stub_table:
%assign v 0
%rep 48
    dq isr_stub_ %+ v
%assign v v + 1
%endrep
