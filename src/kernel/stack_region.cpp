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

namespace {

/* --- Internal Constants --- */

constexpr uint64_t DOUBLE_FAULT_VECTOR = 8;
constexpr uint64_t GUARD_SIZE = 4096;

} // namespace

/* --- Public API --- */

bool is_stack_overflow(uint64_t vector, uint64_t cr2, uint64_t guard_page) {
    // Subtracting cannot wrap the way adding the size to the base could.
    return vector == DOUBLE_FAULT_VECTOR && cr2 >= guard_page &&
           cr2 - guard_page < GUARD_SIZE;
}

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
