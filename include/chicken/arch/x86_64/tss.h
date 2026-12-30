/**
 * @file    include/chicken/arch/x86_64/tss.h
 * @brief   The kernel's Task State Segment and emergency stacks.
 * @usage   kernel_main calls tss_init() after gdt_init(), before idt_init().
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_ARCH_TSS_H
#define CHICKEN_ARCH_TSS_H

#include <chicken/arch/x86_64/tss_layout.h>

namespace chicken::arch {

/** @brief Address range of an emergency stack, [bottom, top). */
struct IstStack {
    uint64_t bottom;
    uint64_t top;
};

/** @brief Fill the TSS, install its descriptor and load the task register. */
void tss_init();

/** @brief @return The selector currently in the task register (STR). */
uint16_t tss_task_register();
/** @brief @return true once TR holds the kernel's TSS selector. */
bool tss_loaded();
/** @brief @return Linear address of the TSS. */
uint64_t tss_address();
/** @brief Bounds of a stack. @param index IST_DOUBLE_FAULT or IST_NMI. @return {0, 0} for any other slot. */
IstStack tss_ist_stack(uint8_t index);
/** @brief Check a TSS slot. @param index IST_DOUBLE_FAULT or IST_NMI. @return true if it points at its stack top. */
bool tss_ist_ready(uint8_t index);

} // namespace chicken::arch

#endif /* CHICKEN_ARCH_TSS_H */
