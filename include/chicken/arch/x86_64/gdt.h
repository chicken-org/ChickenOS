/**
 * @file    include/chicken/arch/x86_64/gdt.h
 * @brief   Kernel Global Descriptor Table.
 * @usage   kernel_main calls gdt_init() before the IDT is installed.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#ifndef CHICKEN_ARCH_GDT_H
#define CHICKEN_ARCH_GDT_H

#include <stdint.h>

namespace chicken::arch {

/** @brief Selector of the 64-bit kernel code segment. */
constexpr uint16_t KERNEL_CODE_SELECTOR = 0x08;
/** @brief Selector of the kernel data segment. */
constexpr uint16_t KERNEL_DATA_SELECTOR = 0x10;

/** @brief Install the kernel GDT and reload all segment registers. */
void gdt_init();

} // namespace chicken::arch

#endif /* CHICKEN_ARCH_GDT_H */
