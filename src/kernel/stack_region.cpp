/**
 * @file    src/kernel/stack_region.cpp
 * @brief   Looks up which known stack holds an address.
 * @usage   Pure logic, also exercised by host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/kernel/stack_region.h>

namespace chicken::kernel {

/* --- Public API --- */

const StackRegion* find_stack(const StackRegion* regions, size_t count,
                              uint64_t address) {
    for (size_t i = 0; i < count; ++i) {
        if (address >= regions[i].low && address < regions[i].high) {
            return &regions[i];
        }
    }
    return nullptr;
}

} // namespace chicken::kernel
