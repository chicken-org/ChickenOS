/**
 * @file    tests/test_tss.cpp
 * @brief   Tests for the TSS layout, GDT descriptor, stack lookup and overflow.
 * @usage   Part of `make test`.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/tss_layout.h>
#include <chicken/kernel/stack_region.h>

#include "test.h"

using namespace chicken;

namespace {

/* --- Private Helpers --- */

void test_layout() {
    CHECK(sizeof(arch::Tss64) == 104);
    CHECK(offsetof(arch::Tss64, rsp) == 0x04);
    CHECK(offsetof(arch::Tss64, ist) == 0x24);
    CHECK(offsetof(arch::Tss64, ist) + sizeof(uint64_t) == 0x2C); // ist[1]
    CHECK(offsetof(arch::Tss64, iopb_offset) == 0x66);
}

void check_descriptor(uint64_t base, uint32_t limit) {
    const arch::SystemDescriptor d = arch::encode_tss_descriptor(base, limit);
    CHECK((d.low & 0xFFFF) == (limit & 0xFFFF));        // limit 15:0
    CHECK(((d.low >> 16) & 0xFFFFFF) == (base & 0xFFFFFF)); // base 23:0
    CHECK(((d.low >> 40) & 0xF) == 0x9);                // available 64-bit TSS
    CHECK(((d.low >> 44) & 1) == 0);                    // S: system segment
    CHECK(((d.low >> 45) & 3) == 0);                    // DPL
    CHECK(((d.low >> 47) & 1) == 1);                    // present
    CHECK(((d.low >> 40) & 0xFF) == 0x89);
    CHECK(((d.low >> 48) & 0xF) == (limit >> 16));      // limit 19:16
    CHECK(((d.low >> 52) & 0xF) == 0);                  // flags
    CHECK(((d.low >> 56) & 0xFF) == ((base >> 24) & 0xFF)); // base 31:24
    CHECK((d.high & 0xFFFFFFFFu) == (base >> 32));      // base 63:32
    CHECK((d.high >> 32) == 0);                         // reserved

    const uint64_t rebuilt_base = ((d.low >> 16) & 0xFFFFFF) |
                                  (((d.low >> 56) & 0xFF) << 24) | (d.high << 32);
    const uint64_t rebuilt_limit = (d.low & 0xFFFF) | (((d.low >> 48) & 0xF) << 16);
    CHECK(rebuilt_base == base);
    CHECK(rebuilt_limit == limit);
}

void test_descriptor() {
    check_descriptor(0xFFFFFFFF80012345ull, 0x67);
    check_descriptor(0x123456789ABCDEF0ull, 0xABCDE); // every field distinct
    const arch::SystemDescriptor d =
        arch::encode_tss_descriptor(0xFFFFFFFF80012345ull, 103);
    CHECK(d.low == 0x8000890123450067ull);
    CHECK(d.high == 0x00000000FFFFFFFFull);
}

void test_stack_lookup() {
    const kernel::StackRegion stacks[] = {
        {"kernel", 0x1000, 0x2000}, {"IST1", 0x2000, 0x3000}, {"IST2", 0x5000, 0x6000}};
    CHECK(kernel::find_stack(stacks, 3, 0x1000) == &stacks[0]); // low is inside
    CHECK(kernel::find_stack(stacks, 3, 0x1FF8) == &stacks[0]);
    CHECK(kernel::find_stack(stacks, 3, 0x2000) == &stacks[1]); // high is not
    CHECK(kernel::find_stack(stacks, 3, 0x2FF8) == &stacks[1]);
    CHECK(kernel::find_stack(stacks, 3, 0x5800) == &stacks[2]);
    CHECK(kernel::find_stack(stacks, 3, 0x0FFF) == nullptr);
    CHECK(kernel::find_stack(stacks, 3, 0x3000) == nullptr);
    CHECK(kernel::find_stack(stacks, 3, 0x6000) == nullptr);
    CHECK(kernel::find_stack(stacks, 3, 0) == nullptr);
    CHECK(kernel::find_stack(stacks, 3, UINT64_MAX) == nullptr);
    CHECK(kernel::find_stack(stacks, 0, 0x1800) == nullptr);
}

void test_stack_overflow() {
    constexpr uint64_t GUARD = 0x7000;
    CHECK(kernel::is_stack_overflow(8, GUARD, GUARD));
    CHECK(kernel::is_stack_overflow(8, GUARD + 0xFFF, GUARD));
    CHECK(!kernel::is_stack_overflow(8, GUARD - 1, GUARD));
    CHECK(!kernel::is_stack_overflow(8, GUARD + 0x1000, GUARD));
    CHECK(!kernel::is_stack_overflow(8, 0, GUARD));
    CHECK(!kernel::is_stack_overflow(14, GUARD, GUARD)); // a plain page fault
    CHECK(!kernel::is_stack_overflow(2, GUARD, GUARD));  // NMI, stale CR2
}

} // namespace

/* --- Public API --- */

void test_tss() {
    test_layout();
    test_descriptor();
    test_stack_lookup();
    test_stack_overflow();
}
