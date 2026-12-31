/**
 * @file    src/kernel/page_fault.cpp
 * @brief   Page fault error code decoding.
 * @usage   Pure logic.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/kernel/page_fault.h>

namespace chicken::kernel {

namespace {

/* --- Internal Constants --- */

constexpr uint64_t PRESENT = 1u << 0; // clear: the page was not mapped
constexpr uint64_t WRITE = 1u << 1;
constexpr uint64_t RESERVED_BIT = 1u << 3;
constexpr uint64_t FETCH = 1u << 4;

} // namespace

/* --- Public API --- */

const char* page_fault_cause(uint64_t error_code) {
    if ((error_code & RESERVED_BIT) != 0) {
        return "reserved bit set in a page table";
    }
    const bool mapped = (error_code & PRESENT) != 0;
    if ((error_code & FETCH) != 0) {
        return mapped ? "execute from a no-execute page" : "execute from an unmapped page";
    }
    if ((error_code & WRITE) != 0) {
        return mapped ? "write to a read-only page" : "write to an unmapped page";
    }
    return mapped ? "read denied by page protection" : "read of an unmapped page";
}

} // namespace chicken::kernel
