/**
 * @file    tests/test_page_fault.cpp
 * @brief   Tests for page fault error code text.
 * @usage   Part of `make test`.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/kernel/page_fault.h>
#include <chicken/lib/string.h>

#include "test.h"

using chicken::kernel::page_fault_cause;

namespace {

bool says(uint64_t code, const char* text) { return strcmp(page_fault_cause(code), text) == 0; }

} // namespace

/* --- Public API --- */

void test_page_fault() {
    CHECK(says(0x0, "read of an unmapped page"));
    CHECK(says(0x2, "write to an unmapped page"));
    CHECK(says(0x3, "write to a read-only page"));
    CHECK(says(0x10, "execute from an unmapped page"));
    CHECK(says(0x11, "execute from a no-execute page"));
    CHECK(says(0x1, "read denied by page protection"));
    CHECK(says(0x9, "reserved bit set in a page table"));
}
