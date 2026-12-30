/**
 * @file    include/chicken/arch/x86_64/paging_switch.h
 * @brief   Turns on NX and write protection and loads a new PML4.
 * @usage   Called once, by kernel_address_space_init().
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_ARCH_X86_64_PAGING_SWITCH_H
#define CHICKEN_ARCH_X86_64_PAGING_SWITCH_H

#include <stdint.h>

namespace chicken::arch {

/**
 * @brief Set EFER.NXE and CR0.WP, then load CR3 and drop every old TLB entry.
 *
 * The CPU must support NX. The new tables must map the running code, stack,
 * GDT, IDT and TSS where they already are.
 *
 * @param pml4_phys Physical address of a complete PML4.
 * @return false, changing nothing, if 5-level paging is active.
 */
bool paging_switch(uint64_t pml4_phys);

} // namespace chicken::arch

#endif /* CHICKEN_ARCH_X86_64_PAGING_SWITCH_H */
