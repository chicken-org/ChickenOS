/**
 * @file    include/chicken/arch/x86_64/gdt.h
 * @brief   Kernel Global Descriptor Table.
 * @usage   kernel_main calls gdt_init() before the IDT is installed.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_ARCH_GDT_H
#define CHICKEN_ARCH_GDT_H

#include <chicken/arch/x86_64/tss_layout.h>
#include <stdint.h>

namespace chicken::arch {

/** @brief Selector of the 64-bit kernel code segment. */
constexpr uint16_t KERNEL_CODE_SELECTOR = 0x08;
/** @brief Selector of the kernel data segment. */
constexpr uint16_t KERNEL_DATA_SELECTOR = 0x10;
/** @brief Selector of the TSS descriptor, which fills slots 3 and 4. */
constexpr uint16_t TSS_SELECTOR = 0x18;

/** @brief Install the kernel GDT and reload all segment registers. */
void gdt_init();
/** @brief Write the TSS slots. @param descriptor Encoded 16-byte descriptor. */
void gdt_install_tss(const SystemDescriptor& descriptor);

} // namespace chicken::arch

#endif /* CHICKEN_ARCH_GDT_H */
