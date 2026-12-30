; ============================================================================
; File      : src/arch/x86_64/ist_stacks.asm
; Usage     : Reserves the emergency stacks the TSS points at (IST1, IST2).
; Copyright : Copyright (c) 2026 ChickenOS Project.
; SPDX-License-Identifier: Apache-2.0
; ============================================================================

IST_STACK_SIZE equ 16384            ; a multiple of 16, so each top is aligned

global ist1_stack_bottom            ; #DF, bounds also used by the backtracer
global ist1_stack_top
global ist2_stack_bottom            ; NMI
global ist2_stack_top

section .bss
alignb 16                           ; the ABI expects 16-byte aligned stacks
ist1_stack_bottom:
    resb IST_STACK_SIZE
ist1_stack_top:
ist2_stack_bottom:
    resb IST_STACK_SIZE
ist2_stack_top:
