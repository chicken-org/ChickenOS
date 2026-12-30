/**
 * @file    include/chicken/arch/x86_64/idt.h
 * @brief   Interrupt Descriptor Table setup.
 * @usage   kernel_main calls idt_init() after tss_init().
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_ARCH_IDT_H
#define CHICKEN_ARCH_IDT_H

#include <stdint.h>

namespace chicken::arch {

/** @brief Fill vectors 0-47 with the assembly stubs and load the IDT. */
void idt_init();
/** @brief Read back a gate's stack switch. @param vector 0-255. @return IST slot, or 0 for none. */
uint8_t idt_gate_ist(uint8_t vector);

} // namespace chicken::arch

#endif /* CHICKEN_ARCH_IDT_H */
