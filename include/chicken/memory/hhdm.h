/**
 * @file    include/chicken/memory/hhdm.h
 * @brief   Higher-Half Direct Map address translation.
 * @usage   Every access to physical RAM goes through phys_to_virt().
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_MEMORY_HHDM_H
#define CHICKEN_MEMORY_HHDM_H

#include <stdint.h>

namespace chicken::memory {

/** @brief Virtual address at which physical address 0 is mapped. */
extern uint64_t g_hhdm_offset;

/** @brief Record the loader's offset. @param offset HHDM base. */
inline void set_hhdm_offset(uint64_t offset) { g_hhdm_offset = offset; }
/** @brief @return The HHDM base. */
inline uint64_t hhdm_offset() { return g_hhdm_offset; }
/** @brief Translate. @param physical Physical address. @return HHDM pointer. */
inline void* phys_to_virt(uint64_t physical) {
    return reinterpret_cast<void*>(physical + g_hhdm_offset);
}
/** @brief Translate back. @param address Pointer inside the HHDM only, not a kernel image address. @return Physical address. */
inline uint64_t virt_to_phys(const void* address) {
    return reinterpret_cast<uint64_t>(address) - g_hhdm_offset;
}

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_HHDM_H */
