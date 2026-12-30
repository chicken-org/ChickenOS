; ============================================================================
; File      : src/arch/x86_64/boot.asm
; Usage     : 32-bit entry: checks the CPU, builds page tables, enters Long Mode.
; Copyright : Copyright (c) 2026 ChickenOS Project. All rights reserved.
; ============================================================================

PAGE_PRESENT_RW equ 0x03            ; present | writable
PAGE_HUGE       equ 0x80            ; PS bit: PD entry maps 2 MiB directly
CR4_PAE         equ 1 << 5
CR0_PG          equ 1 << 31
MSR_EFER        equ 0xC0000080
EFER_LME        equ 1 << 8          ; Long Mode Enable
EFLAGS_ID       equ 1 << 21         ; togglable only if CPUID exists
CPUID_LM        equ 1 << 29         ; leaf 0x80000001 EDX
COM1            equ 0x3F8

global _start
global boot_magic
global boot_mbi
extern long_mode_entry

section .text
bits 32
_start:
    cli
    cld
    mov [boot_magic], eax           ; save before CPUID and friends clobber them
    mov [boot_mbi], ebx
    mov esp, boot_stack_top

    ; CPUID exists if EFLAGS.ID can be flipped
    pushfd
    pop eax
    mov ecx, eax
    xor eax, EFLAGS_ID
    push eax
    popfd
    pushfd
    pop eax
    push ecx
    popfd                           ; restore the original flags
    cmp eax, ecx
    je cpu_unsupported

    mov eax, 0x80000000             ; highest extended leaf
    cpuid
    cmp eax, 0x80000001
    jb cpu_unsupported
    mov eax, 0x80000001
    cpuid
    test edx, CPUID_LM
    jz cpu_unsupported

    ; PML4[0] -> PDPT
    mov eax, pdpt
    or eax, PAGE_PRESENT_RW
    mov [pml4], eax

    ; PDPT[0..3] -> four page directories (1 GiB each)
    mov eax, page_directories
    or eax, PAGE_PRESENT_RW
    xor ecx, ecx
.fill_pdpt:
    mov [pdpt + ecx * 8], eax
    add eax, 4096
    inc ecx
    cmp ecx, 4
    jne .fill_pdpt

    ; 2048 huge pages = 4 GiB. Upper dwords stay zero (.bss).
    mov eax, PAGE_PRESENT_RW | PAGE_HUGE
    xor ecx, ecx
.fill_pd:
    mov [page_directories + ecx * 8], eax
    add eax, 0x200000
    inc ecx
    cmp ecx, 2048
    jne .fill_pd

    ; Order matters: CR3, PAE, LME, then PG
    mov eax, pml4
    mov cr3, eax
    mov eax, cr4
    or eax, CR4_PAE
    mov cr4, eax
    mov ecx, MSR_EFER
    rdmsr
    or eax, EFER_LME
    wrmsr
    mov eax, cr0
    or eax, CR0_PG
    mov cr0, eax

    lgdt [boot_gdt_pointer]
    jmp 0x08:long_mode_entry        ; far jump loads the 64-bit code segment

; No Long Mode: report on COM1, since no display is set up for us yet.
cpu_unsupported:
    mov esi, unsupported_text
.next:
    lodsb
    test al, al
    jz .hang
    mov dx, COM1
    out dx, al
    jmp .next
.hang:
    hlt
    jmp .hang

section .rodata
unsupported_text: db "[FAIL] ChickenOS needs an x86_64 CPU", 13, 10, 0

align 8
boot_gdt:
    dq 0                            ; null descriptor
    dq 0x00AF9A000000FFFF           ; 0x08: 64-bit code (L=1)
    dq 0x00CF92000000FFFF           ; 0x10: data
boot_gdt_pointer:
    dw boot_gdt_pointer - boot_gdt - 1
    dd boot_gdt

section .bss
align 4096                          ; paging structures must be page aligned
pml4:             resb 4096
pdpt:             resb 4096
page_directories: resb 4096 * 4
boot_magic:       resd 1
boot_mbi:         resd 1
alignb 16
                  resb 256          ; tiny stack for the 32-bit checks
boot_stack_top:
