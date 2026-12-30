/**
 * @file    include/chicken/arch/x86_64/cpu.h
 * @brief   Inline wrappers for privileged CPU instructions.
 * @usage   Included by C and C++ code that controls interrupts or halts.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#ifndef CHICKEN_ARCH_CPU_H
#define CHICKEN_ARCH_CPU_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Disable maskable interrupts. */
static inline void cpu_cli(void) { __asm__ volatile("cli" ::: "memory"); }

/** @brief Enable maskable interrupts. */
static inline void cpu_sti(void) { __asm__ volatile("sti" ::: "memory"); }

/**
 * @brief Enable interrupts and sleep until one arrives.
 * STI takes effect after the next instruction, so no wakeup can be lost.
 */
static inline void cpu_sti_hlt(void) { __asm__ volatile("sti; hlt" ::: "memory"); }

/** @brief Stop this CPU permanently. */
static inline __attribute__((noreturn)) void cpu_halt_forever(void) {
    for (;;) {
        __asm__ volatile("cli; hlt");
    }
}

/** @brief Read CR2. @return Faulting address of the last page fault. */
static inline uint64_t cpu_read_cr2(void) {
    uint64_t value;
    __asm__ volatile("mov %%cr2, %0" : "=r"(value));
    return value;
}

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_ARCH_CPU_H */
