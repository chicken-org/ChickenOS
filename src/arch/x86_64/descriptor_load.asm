; ============================================================================
; File      : src/arch/x86_64/descriptor_load.asm
; Usage     : Loads the GDT and IDT on behalf of gdt.cpp and idt.cpp.
; Copyright : Copyright (c) 2026 ChickenOS Project. All rights reserved.
; ============================================================================

global gdt_load
global idt_load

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
