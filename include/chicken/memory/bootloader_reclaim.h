/**
 * @file    include/chicken/memory/bootloader_reclaim.h
 * @brief   Frees the loader's memory once nothing lives in it any more.
 * @usage   kernel_main calls it once, after our page tables are loaded.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_MEMORY_BOOTLOADER_RECLAIM_H
#define CHICKEN_MEMORY_BOOTLOADER_RECLAIM_H

#include <chicken/kernel/boot_info.h>
#include <chicken/memory/reclaim.h>

namespace chicken::memory {

/**
 * @brief Locate CR3, the GDT, IDT, stack and RSDP, then give every other
 * bootloader reclaimable page to the PMM. No loader data may be read afterwards.
 * @param info  Boot facts; supplies the RSDP address and the HHDM offset.
 * @param stats Receives what was freed and kept.
 * @return false, freeing nothing, if a live structure could not be located.
 */
bool reclaim_bootloader_memory(const kernel::BootInfo& info, ReclaimStats& stats);

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_BOOTLOADER_RECLAIM_H */
