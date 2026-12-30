; ============================================================================
; File      : src/arch/x86_64/descriptor_load.asm
; Usage     : Loads the GDT, IDT and task register for gdt, idt and tss.cpp.
; Copyright : Copyright (c) 2026 ChickenOS Project.
; SPDX-License-Identifier: Apache-2.0
; ============================================================================

global gdt_load
global idt_load
global tss_load

section .text
bits 64

; void gdt_load(const DescriptorPointer* pointer)
gdt_load:
    lgdt [rdi]
    push qword 0x08                 ; new CS
    lea rax, [rel .reload]
    push rax
    retfq                           ; far return is how 64-bit code reloads CS
.reload:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    ret

; void idt_load(const DescriptorPointer* pointer)
idt_load:
    lidt [rdi]
    ret

; void tss_load(uint16_t selector)
tss_load:
    ltr di                          ; also marks the descriptor busy
    ret
