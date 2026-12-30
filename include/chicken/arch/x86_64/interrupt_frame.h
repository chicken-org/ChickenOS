/**
 * @file    include/chicken/arch/x86_64/interrupt_frame.h
 * @brief   Register snapshot built by the ISR/IRQ stubs.
 * @usage   Shared by the interrupt dispatcher and Chicken Panic.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_ARCH_INTERRUPT_FRAME_H
#define CHICKEN_ARCH_INTERRUPT_FRAME_H

#include <stdint.h>

namespace chicken::arch {

/**
 * @brief Stack layout at dispatch time, lowest address first.
 * Must mirror src/arch/x86_64/isr_stubs.asm: the last register pushed (r15)
 * comes first, and the CPU-pushed words come last.
 */
struct InterruptFrame {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
    uint64_t vector;     /**< Pushed by the stub. */
    uint64_t error_code; /**< Pushed by the CPU, or 0 by the stub. */
    uint64_t rip, cs, rflags, rsp, ss; /**< Pushed by the CPU. */
};

static_assert(sizeof(InterruptFrame) == 22 * sizeof(uint64_t),
              "InterruptFrame must match the assembly stubs");

} // namespace chicken::arch

#endif /* CHICKEN_ARCH_INTERRUPT_FRAME_H */
