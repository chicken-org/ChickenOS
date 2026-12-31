/**
 * @file    tests/test_page_table.cpp
 * @brief   Tests for the 4-level page-table helpers.
 * @usage   Part of `make test`.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/page_table.h>

#include "test.h"

using namespace chicken::memory;

namespace {

/* --- Internal Constants --- */

constexpr size_t FRAMES = 24;
constexpr uint64_t FAKE_BASE = 0x100000;
constexpr uint64_t W = PAGE_WRITABLE;
constexpr uint64_t U = PAGE_USER;
constexpr uint64_t NX = PAGE_NO_EXECUTE;
constexpr uint64_t HIGH = 0xFFFFFFFF80000000ull;
constexpr PageResult OK = PageResult::Ok;

/* --- Private Helpers --- */

/** Table frames on the caller's stack, with leak and double-free tracking. */
struct FakeMemory {
    alignas(4096) uint64_t frames[FRAMES][PAGE_TABLE_ENTRIES] = {};
    bool live[FRAMES] = {};
    int attempts = 0;
    int fail_at = 0; // 1-based alloc_table call that fails; 0 = never
    int bad_frees = 0;
    uint64_t pml4 = 0;
    PageTableOps ops{this, allocate, release, reach};

    FakeMemory() { allocate(this, pml4); attempts = 0; }

    static bool allocate(void* context, uint64_t& out_phys) {
        auto& m = *static_cast<FakeMemory*>(context);
        if (++m.attempts == m.fail_at) {
            return false;
        }
        for (size_t i = 0; i < FRAMES; ++i) {
            if (!m.live[i]) {
                m.live[i] = true;
                for (uint64_t& entry : m.frames[i]) {
                    entry = 0;
                }
                out_phys = FAKE_BASE + i * PAGE_SIZE;
                return true;
            }
        }
        return false;
    }
    static void release(void* context, uint64_t phys) {
        auto& m = *static_cast<FakeMemory*>(context);
        const size_t i = (phys - FAKE_BASE) / PAGE_SIZE;
        if (phys < FAKE_BASE || i >= FRAMES || !m.live[i]) {
            ++m.bad_frees;
            return;
        }
        m.live[i] = false;
    }
    static void* reach(void* context, uint64_t phys) {
        auto& m = *static_cast<FakeMemory*>(context);
        const size_t i = (phys - FAKE_BASE) / PAGE_SIZE;
        return phys >= FAKE_BASE && i < FRAMES ? m.frames[i] : nullptr;
    }

    size_t tables() const {
        size_t count = 0;
        for (const bool in_use : live) {
            count += in_use;
        }
        return count;
    }
    /** The entry at a level (0 = PML4) on the way to virt. */
    uint64_t& entry(uint64_t virt, int level) {
        const PageIndices i = page_indices(virt);
        const size_t index[4] = {i.pml4, i.pdpt, i.pd, i.pt};
        uint64_t phys = pml4;
        for (int at = 0; at < level; ++at) {
            phys = frames[(phys - FAKE_BASE) / PAGE_SIZE][index[at]] & PAGE_ADDR_MASK;
        }
        return frames[(phys - FAKE_BASE) / PAGE_SIZE][index[level]];
    }
    PageResult map(uint64_t virt, uint64_t phys, uint64_t flags = W) {
        return map_page(ops, pml4, virt, phys, flags);
    }
    PageResult unmap(uint64_t virt, bool prune = true) {
        uint64_t phys = 0;
        return unmap_page(ops, pml4, virt, phys, prune);
    }
    PageResult look(uint64_t virt, Translation& out) {
        return translate(ops, pml4, virt, out);
    }
};

void test_addresses() {
    CHECK(is_canonical(0) && is_canonical(0x00007FFFFFFFFFFFull));
    CHECK(!is_canonical(0x0000800000000000ull));
    CHECK(!is_canonical(0xFFFF7FFFFFFFFFFFull));
    CHECK(is_canonical(0xFFFF800000000000ull) && is_canonical(UINT64_MAX));

    PageIndices i = page_indices(0xFFFF800000000000ull);
    CHECK(i.pml4 == 256 && i.pdpt == 0 && i.pd == 0 && i.pt == 0);
    i = page_indices((1ull << 39) | (2ull << 30) | (3ull << 21) | (4ull << 12) | 5);
    CHECK(i.pml4 == 1 && i.pdpt == 2 && i.pd == 3 && i.pt == 4);
    i = page_indices(UINT64_MAX);
    CHECK(i.pml4 == 511 && i.pdpt == 511 && i.pd == 511 && i.pt == 511);
}

void test_map_translate() {
    FakeMemory m;
    const uint64_t places[] = {0, 0x1000, HIGH, 0xFFFF800000000000ull};
    uint64_t phys = 0; // includes physical 0
    for (const uint64_t virt : places) {
        CHECK(m.map(virt, phys) == OK);
        Translation t{};
        CHECK(m.look(virt + 0xABC, t) == OK);
        CHECK(t.phys == phys + 0xABC && t.page_size == PAGE_SIZE);
        CHECK(t.flags == (PAGE_PRESENT | W));
        for (int level = 0; level < 3; ++level) {
            CHECK((m.entry(virt, level) & (NX | U)) == 0);
        }
        phys += 0x7000;
    }
    Translation t{};
    CHECK(m.look(0x5000, t) == PageResult::NotMapped);
    CHECK(m.look(0x0000800000000000ull, t) == PageResult::NonCanonical);

    CHECK(m.map(0x2000, 0x3000, W | NX) == OK);
    CHECK((m.entry(0x2000, 3) & NX) != 0);
    CHECK((m.entry(0x2000, 2) & NX) == 0);
    CHECK(m.map(0x3000, 0x3000, PAGE_HUGE) == OK); // PAT bit is not stored
    CHECK((m.entry(0x3000, 3) & PAGE_HUGE) == 0);
}

void test_user_propagation() {
    FakeMemory m;
    Translation t{};
    CHECK(m.map(HIGH, 0x1000, 0) == OK);
    CHECK((m.entry(HIGH, 0) & (U | W)) == 0);
    CHECK(m.map(HIGH + PAGE_SIZE, 0x2000, U) == OK);
    for (int level = 0; level < 3; ++level) {
        CHECK((m.entry(HIGH, level) & U) != 0);
    }
    CHECK(m.look(HIGH + PAGE_SIZE, t) == OK && (t.flags & U) != 0);
    CHECK(m.look(HIGH, t) == OK && (t.flags & U) == 0); // neighbour unchanged
}

void test_rejections() {
    FakeMemory m;
    CHECK(m.map(0x0000800000000000ull, 0) == PageResult::NonCanonical);
    CHECK(m.map(0x1001, 0) == PageResult::Unaligned);
    CHECK(m.map(0x1000, 1) == PageResult::Unaligned);
    CHECK(m.map(0x1000, 1ull << 52) == PageResult::InvalidPhys);
    CHECK(map_page(m.ops, 0, 0x1000, 0, 0) == PageResult::InvalidPhys);
    CHECK(map_page(m.ops, FAKE_BASE + 1, 0x1000, 0, 0) == PageResult::InvalidPhys);
    CHECK(map_page(m.ops, 1ull << 52, 0x1000, 0, 0) == PageResult::InvalidPhys);
    CHECK(map_page(m.ops, 0x9000000, 0x1000, 0, 0) == PageResult::InvalidPhys);
    PageTableOps broken = m.ops;
    broken.alloc_table = nullptr;
    CHECK(map_page(broken, m.pml4, 0x1000, 0, 0) == PageResult::NullCallback);
    CHECK(map_range(broken, m.pml4, 0x1000, 0, PAGE_SIZE, 0) ==
          PageResult::NullCallback);
    broken = m.ops;
    broken.phys_to_virt = nullptr;
    Translation t{};
    uint64_t phys = 0;
    CHECK(map_page(broken, m.pml4, 0x1000, 0, 0) == PageResult::NullCallback);
    CHECK(translate(broken, m.pml4, 0x1000, t) == PageResult::NullCallback);
    CHECK(unmap_page(broken, m.pml4, 0x1000, phys) == PageResult::NullCallback);
    CHECK(update_flags(broken, m.pml4, 0x1000, 0) == PageResult::NullCallback);
    CHECK(m.tables() == 1); // nothing above allocated anything

    CHECK(m.map(0x1000, 0x5000, 0) == OK);
    const uint64_t leaf = m.entry(0x1000, 3);
    const uint64_t top = m.entry(0x1000, 0);
    CHECK(m.map(0x1000, 0x6000, W | U) == PageResult::AlreadyMapped);
    CHECK(m.entry(0x1000, 3) == leaf && m.entry(0x1000, 0) == top);
}

void test_huge_pages() {
    FakeMemory m;
    // Build PML4 -> PDPT by hand: one 1 GiB page and one PD with a 2 MiB page.
    uint64_t pdpt = 0;
    uint64_t pd = 0;
    CHECK(FakeMemory::allocate(&m, pdpt) && FakeMemory::allocate(&m, pd));
    m.entry(0, 0) = pdpt | PAGE_PRESENT | W | U;
    const uint64_t gig = PAGE_SIZE_1G;
    m.entry(gig, 1) = 0x80000000ull | PAGE_PRESENT | PAGE_HUGE | W | (1ull << 12);
    m.entry(0, 1) = pd | PAGE_PRESENT | W | U;
    m.entry(PAGE_SIZE_2M, 2) = 0x600000ull | PAGE_PRESENT | PAGE_HUGE | U | NX;

    Translation t{};
    CHECK(m.look(gig + 0x12345678, t) == OK);
    CHECK(t.phys == 0x80000000ull + 0x12345678 && t.page_size == PAGE_SIZE_1G);
    CHECK(t.flags == (PAGE_PRESENT | PAGE_HUGE | W));
    CHECK(m.look(PAGE_SIZE_2M + 0x1ABCD, t) == OK);
    CHECK(t.phys == 0x600000ull + 0x1ABCD && t.page_size == PAGE_SIZE_2M);
    CHECK(t.flags == (PAGE_PRESENT | PAGE_HUGE | U | NX));

    const uint64_t big = m.entry(gig, 1);
    const uint64_t medium = m.entry(PAGE_SIZE_2M, 2);
    const uint64_t inside[] = {gig + 0x3000, PAGE_SIZE_2M + 0x3000};
    for (const uint64_t virt : inside) {
        CHECK(m.map(virt, 0x1000) == PageResult::HugePageConflict);
        CHECK(m.unmap(virt) == PageResult::HugePageConflict);
        CHECK(update_flags(m.ops, m.pml4, virt, W) == PageResult::HugePageConflict);
        CHECK(map_range(m.ops, m.pml4, virt, 0, PAGE_SIZE, W) ==
              PageResult::HugePageConflict);
    }
    CHECK(m.entry(gig, 1) == big && m.entry(PAGE_SIZE_2M, 2) == medium);
    CHECK(m.tables() == 3 && m.bad_frees == 0);
}

void test_update_flags() {
    FakeMemory m;
    Translation t{};
    CHECK(m.map(HIGH, 0x9000, 0) == OK);
    m.entry(HIGH, 3) |= PAGE_ACCESSED | PAGE_DIRTY;
    CHECK(update_flags(m.ops, m.pml4, HIGH, W | U | NX) == OK);
    CHECK(m.look(HIGH, t) == OK && t.phys == 0x9000);
    CHECK(t.flags == (PAGE_PRESENT | W | U | NX | PAGE_ACCESSED | PAGE_DIRTY));
    for (int level = 0; level < 3; ++level) {
        CHECK((m.entry(HIGH, level) & (W | U)) == (W | U));
        CHECK((m.entry(HIGH, level) & NX) == 0);
    }
    CHECK(update_flags(m.ops, m.pml4, HIGH, 0) == OK);
    CHECK(m.look(HIGH, t) == OK && (t.flags & (W | U | NX)) == 0);
    CHECK(update_flags(m.ops, m.pml4, HIGH + PAGE_SIZE, W) == PageResult::NotMapped);
    CHECK(update_flags(m.ops, m.pml4, 0x1000, W) == PageResult::NotMapped);
    CHECK(update_flags(m.ops, m.pml4, HIGH + 1, W) == PageResult::Unaligned);
    CHECK(update_flags(m.ops, m.pml4, 1ull << 47, W) == PageResult::NonCanonical);
}

void test_pat() {
    FakeMemory m;
    Translation t{};
    constexpr uint64_t WC = PAGE_PAT | PAGE_WRITE_THROUGH;
    constexpr uint64_t BIT7 = 1ull << 7;
    CHECK(m.map(HIGH, 0x9000, W | WC) == OK);
    CHECK((m.entry(HIGH, 3) & BIT7) != 0);
    CHECK((m.entry(HIGH, 3) & PAGE_WRITE_THROUGH) != 0);
    CHECK((m.entry(HIGH, 3) & PAGE_ADDR_MASK) == 0x9000); // bit 12 is address here
    for (int level = 0; level < 3; ++level) {
        CHECK((m.entry(HIGH, level) & BIT7) == 0); // there it would mean a large page
    }
    CHECK(m.look(HIGH, t) == OK && t.phys == 0x9000);
    CHECK(t.flags == (PAGE_PRESENT | W | WC));

    CHECK(update_flags(m.ops, m.pml4, HIGH, W) == OK); // caching follows the flags
    CHECK((m.entry(HIGH, 3) & (BIT7 | PAGE_WRITE_THROUGH)) == 0);
    CHECK(update_flags(m.ops, m.pml4, HIGH, WC) == OK);
    CHECK(m.look(HIGH, t) == OK && t.flags == (PAGE_PRESENT | WC));
    uint64_t phys = 0;
    CHECK(unmap_page(m.ops, m.pml4, HIGH, phys) == OK && phys == 0x9000);
}

uint64_t flushed_address;
size_t flushes;

void count_flush(void*, uint64_t virt) {
    flushed_address = virt;
    ++flushes;
}

void test_flush() {
    FakeMemory m;
    m.ops.flush = count_flush;
    uint64_t phys = 0;
    flushes = 0;
    CHECK(m.map(HIGH, 0x9000, W) == OK);
    CHECK(flushes == 0); // nothing can be cached for a page that was absent
    CHECK(update_flags(m.ops, m.pml4, HIGH, 0) == OK);
    CHECK(flushes == 1 && flushed_address == HIGH);
    CHECK(update_flags(m.ops, m.pml4, HIGH + PAGE_SIZE, 0) != OK);
    CHECK(flushes == 1);
    CHECK(unmap_page(m.ops, m.pml4, HIGH, phys, false) == OK);
    CHECK(flushes == 2 && flushed_address == HIGH);
}

void test_effective_permissions() {
    FakeMemory m;
    Translation t{};
    CHECK(m.map(HIGH, 0x1000, W | U) == OK);
    for (int level = 0; level < 3; ++level) {
        const uint64_t saved = m.entry(HIGH, level);
        m.entry(HIGH, level) = saved & ~W;
        CHECK(m.look(HIGH, t) == OK && (t.flags & (W | U)) == U);
        m.entry(HIGH, level) = saved & ~U;
        CHECK(m.look(HIGH, t) == OK && (t.flags & (W | U)) == W);
        m.entry(HIGH, level) = saved | NX;
        CHECK(m.look(HIGH, t) == OK && (t.flags & NX) != 0);
        m.entry(HIGH, level) = saved;
    }
}

void test_unmap_and_prune() {
    FakeMemory m;
    uint64_t phys = 0;
    CHECK(m.map(0, 0x7000) == OK && m.tables() == 4);
    CHECK(unmap_page(m.ops, m.pml4, 0, phys) == OK && phys == 0x7000);
    CHECK(m.tables() == 1 && m.entry(0, 0) == 0);
    CHECK(m.unmap(0) == PageResult::NotMapped);
    CHECK(m.unmap(1) == PageResult::Unaligned);
    CHECK(m.unmap(1ull << 47) == PageResult::NonCanonical);

    // Siblings at every level keep their shared tables.
    CHECK(m.map(0, 0x1000) == OK);
    CHECK(m.map(PAGE_SIZE, 0x2000) == OK);      // same PT
    CHECK(m.map(PAGE_SIZE_2M, 0x3000) == OK);   // new PT
    CHECK(m.map(PAGE_SIZE_1G, 0x4000) == OK);   // new PD and PT
    CHECK(m.tables() == 7);
    CHECK(m.unmap(PAGE_SIZE) == OK && m.tables() == 7);
    CHECK(m.unmap(PAGE_SIZE_1G) == OK && m.tables() == 5);
    CHECK(m.unmap(PAGE_SIZE_2M) == OK && m.tables() == 4);
    Translation t{};
    CHECK(m.look(0, t) == OK && t.phys == 0x1000);
    CHECK(m.unmap(0) == OK && m.tables() == 1);

    CHECK(m.map(0, 0x1000) == OK);
    CHECK(m.unmap(0, false) == OK && m.tables() == 4);
    CHECK(m.map(0, 0x1000) == OK && m.tables() == 4); // tables reused
    PageTableOps keep = m.ops;
    keep.free_table = nullptr;
    CHECK(unmap_page(keep, m.pml4, 0, phys) == OK && m.tables() == 4);
    CHECK(m.bad_frees == 0);
}

void test_out_of_memory() {
    for (int fail = 1; fail <= 3; ++fail) {
        FakeMemory m;
        m.fail_at = fail;
        CHECK(m.map(HIGH, 0x1000) == PageResult::OutOfMemory);
        CHECK(m.tables() == 1 && m.bad_frees == 0);
        CHECK(m.entry(HIGH, 0) == 0);
        m.fail_at = 0;
        CHECK(m.map(HIGH, 0x1000) == OK);
    }
    // Without free_table the partial tables stay linked, and are reused.
    FakeMemory m;
    m.fail_at = 3;
    PageTableOps keep = m.ops;
    keep.free_table = nullptr;
    CHECK(map_page(keep, m.pml4, HIGH, 0, W) == PageResult::OutOfMemory);
    CHECK(m.tables() == 3 && m.entry(HIGH, 0) != 0);
    CHECK(m.map(HIGH, 0) == OK && m.tables() == 4);
}

void test_ranges() {
    FakeMemory m;
    const uint64_t start = PAGE_SIZE_2M - 2 * PAGE_SIZE; // crosses into a second PT
    const uint64_t length = 5 * PAGE_SIZE;
    CHECK(map_range(m.ops, m.pml4, start, 0x40000, length, W) == OK);
    CHECK(m.tables() == 5);
    Translation t{};
    for (uint64_t offset = 0; offset < length; offset += PAGE_SIZE) {
        CHECK(m.look(start + offset, t) == OK && t.phys == 0x40000 + offset);
    }
    CHECK(unmap_range(m.ops, m.pml4, start, length + PAGE_SIZE) ==
          PageResult::NotMapped);
    CHECK(m.look(start, t) == OK); // nothing was removed
    CHECK(unmap_range(m.ops, m.pml4, start, length) == OK && m.tables() == 1);

    CHECK(map_range(m.ops, m.pml4, 0x1000, 0, 0, W) == PageResult::InvalidRange);
    CHECK(unmap_range(m.ops, m.pml4, 0x1000, 0) == PageResult::InvalidRange);
    CHECK(map_range(m.ops, m.pml4, 0x1000, 0, 100, W) == PageResult::Unaligned);
    CHECK(map_range(m.ops, m.pml4, 0x1001, 0, PAGE_SIZE, W) == PageResult::Unaligned);
    CHECK(map_range(m.ops, m.pml4, 0x1000, 1, PAGE_SIZE, W) == PageResult::Unaligned);
    CHECK(map_range(m.ops, m.pml4, UINT64_MAX - PAGE_SIZE + 1, 0, 2 * PAGE_SIZE, W) ==
          PageResult::InvalidRange); // wraps
    CHECK(map_range(m.ops, m.pml4, 0x00007FFFFFFFF000ull, 0, 2 * PAGE_SIZE, W) ==
          PageResult::NonCanonical); // runs into the hole
    CHECK(map_range(m.ops, m.pml4, 0x1000, PAGE_ADDR_MASK, 2 * PAGE_SIZE, W) ==
          PageResult::InvalidPhys);
    CHECK(m.tables() == 1);
    // The very last page is a valid range of one.
    CHECK(map_range(m.ops, m.pml4, UINT64_MAX - PAGE_SIZE + 1, 0x1000, PAGE_SIZE, W) ==
          OK);
    CHECK(unmap_range(m.ops, m.pml4, UINT64_MAX - PAGE_SIZE + 1, PAGE_SIZE) == OK);

    // Conflict on the fourth page: nothing changes.
    CHECK(m.map(start + 3 * PAGE_SIZE, 0x1000, 0) == OK);
    const size_t before = m.tables();
    CHECK(map_range(m.ops, m.pml4, start, 0x40000, length, W | U) ==
          PageResult::AlreadyMapped);
    CHECK(m.tables() == before && m.look(start, t) == PageResult::NotMapped);
    CHECK((m.entry(start + 3 * PAGE_SIZE, 0) & (W | U)) == 0);
}

void test_range_rollback() {
    FakeMemory m;
    const uint64_t start = PAGE_SIZE_2M - 3 * PAGE_SIZE;
    CHECK(m.map(0, 0x1000) == OK); // PDPT, PD and the first PT exist
    const size_t before = m.tables();
    m.attempts = 0;
    m.fail_at = 1; // the second PT, needed by the fourth page
    CHECK(map_range(m.ops, m.pml4, start, 0x40000, 5 * PAGE_SIZE, W) ==
          PageResult::OutOfMemory);
    CHECK(m.tables() == before && m.bad_frees == 0);
    Translation t{};
    for (uint64_t page = 0; page < 5; ++page) {
        CHECK(m.look(start + page * PAGE_SIZE, t) == PageResult::NotMapped);
    }
    CHECK(m.look(0, t) == OK);

    // Every failing allocation of a range starting from an empty PML4.
    for (int fail = 1; fail <= 4; ++fail) {
        FakeMemory empty;
        empty.fail_at = fail;
        CHECK(map_range(empty.ops, empty.pml4, start, 0, 5 * PAGE_SIZE, W) ==
              PageResult::OutOfMemory);
        CHECK(empty.tables() == 1 && empty.bad_frees == 0);
    }
}

} // namespace

/* --- Public API --- */

void test_page_table() {
    test_addresses();
    test_map_translate();
    test_user_propagation();
    test_rejections();
    test_huge_pages();
    test_update_flags();
    test_pat();
    test_flush();
    test_effective_permissions();
    test_unmap_and_prune();
    test_out_of_memory();
    test_ranges();
    test_range_rollback();
}
