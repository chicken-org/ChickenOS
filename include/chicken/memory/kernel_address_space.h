/**
 * @file    include/chicken/memory/kernel_address_space.h
 * @brief   Replaces the loader's page tables with the kernel's own.
 * @usage   kernel_main calls this once, after pmm_init().
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_MEMORY_KERNEL_ADDRESS_SPACE_H
#define CHICKEN_MEMORY_KERNEL_ADDRESS_SPACE_H

#include <chicken/kernel/boot_info.h>

namespace chicken::memory {

/**
 * @brief Plan, build and load the kernel's address space.
 * @param info Boot description; nothing it points at is loader memory.
 * @return nullptr once the new tables are active, else why they are not. On
 *         failure the loader's tables are still loaded.
 */
const char* kernel_address_space_init(const kernel::BootInfo& info);

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_KERNEL_ADDRESS_SPACE_H */
