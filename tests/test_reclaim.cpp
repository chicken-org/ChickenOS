/**
 * @file    tests/test_reclaim.cpp
 * @brief   Tests for choosing and freeing bootloader reclaimable memory.
 * @usage   Part of `make test`.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/hhdm.h>
#include <chicken/memory/pmm.h>

#include "test.h"

using namespace chicken::memory;

namespace {

/* --- Internal Constants --- */

constexpr uint64_t F = FRAME_SIZE;
constexpr uint64_t MB = LOW_MEMORY_LIMIT;
constexpr RegionType USE = RegionType::Usable;
constexpr RegionType RECLAIM = RegionType::BootloaderReclaimable;
constexpr RegionType ACPI = RegionType::AcpiReclaimable;
constexpr size_t CAP = 16;

/* --- Private Helpers --- */

/** One pass over a small map. */
struct Pass {
    Region out[CAP]{};
    PhysRange released[CAP]{};
    size_t count = 0;
    size_t released_count = 0;
    ReclaimStats stats{};

    Pass(const Region* in, size_t n, const PhysRange* needed = nullptr,
         size_t needed_count = 0, size_t capacity = CAP) {
        count = plan_reclaim(in, n, needed, needed_count, out, capacity, released,
                             released_count, stats);
    }
    bool region(size_t i, uint64_t base, uint64_t length, RegionType type) const {
        return i < count && out[i].base == base && out[i].length == length &&
               out[i].type == type;
    }
};

void test_several_regions() {
    const Region map[] = {{MB, 4 * F, USE},
                          {MB + 4 * F, 2 * F, RECLAIM},
                          {MB + 6 * F, 2 * F, USE},
                          {MB + 16 * F, 3 * F, RECLAIM},
                          {MB + 32 * F, F, ACPI}};
    const Pass pass(map, 5);
    CHECK(pass.count == 3);
    CHECK(pass.region(0, MB, 8 * F, USE)); // joined with both neighbours
    CHECK(pass.region(1, MB + 16 * F, 3 * F, USE));
    CHECK(pass.region(2, MB + 32 * F, F, ACPI));
    CHECK(pass.released_count == 2 && pass.stats.bytes == 5 * F);
    CHECK(pass.released[0].base == MB + 4 * F && pass.released[0].length == 2 * F);
    CHECK(pass.stats.kept_regions == 0);
    CHECK(reclaimable_bytes(map, 5) == 5 * F);
}

void test_unaligned_edges() {
    const Region map[] = {{MB + 0x800, 3 * F, RECLAIM}};
    const Pass pass(map, 1);
    CHECK(pass.released_count == 1);
    CHECK(pass.released[0].base == MB + F && pass.released[0].length == 2 * F);
    CHECK(pass.region(0, MB + 0x800, 0x800, RECLAIM));
    CHECK(pass.region(1, MB + F, 2 * F, USE));
    CHECK(pass.region(2, MB + 3 * F, 0x800, RECLAIM));

    const Region sliver[] = {{MB + 0x100, F, RECLAIM}};
    CHECK(Pass(sliver, 1).stats.bytes == 0);
    const Region top[] = {{UINT64_MAX - 100, 100, RECLAIM}};
    CHECK(Pass(top, 1).stats.bytes == 0);
}

void test_low_memory() {
    const Region map[] = {{0, F, RECLAIM}, {MB - 2 * F, 5 * F, RECLAIM}};
    const Pass pass(map, 2);
    CHECK(pass.region(0, 0, F, RECLAIM));
    CHECK(pass.region(1, MB - 2 * F, 2 * F, RECLAIM));
    CHECK(pass.region(2, MB, 3 * F, USE));
    CHECK(pass.stats.bytes == 3 * F && pass.released[0].base == MB);
    // Needed memory below 1 MiB is safe anyway, so the rest is still freed.
    const PhysRange low{MB - F, 16};
    const Pass again(map, 2, &low, 1);
    CHECK(again.stats.bytes == 3 * F && again.stats.kept_regions == 0);
}

void test_needed_region() {
    const Region map[] = {{MB, 4 * F, RECLAIM}, {MB + 8 * F, 4 * F, RECLAIM}};
    const PhysRange needed{MB + 11 * F + 0xFFF, 1}; // its very last byte
    const Pass pass(map, 2, &needed, 1);
    CHECK(pass.region(0, MB, 4 * F, USE));
    CHECK(pass.region(1, MB + 8 * F, 4 * F, RECLAIM));
    CHECK(pass.stats.kept_regions == 1 && pass.stats.bytes == 4 * F);
    // One byte before, or right after, keeps nothing.
    const PhysRange outside[] = {{MB + 8 * F - 1, 1}, {MB + 12 * F, F}, {MB, 0}};
    CHECK(Pass(map, 2, outside, 3).stats.kept_regions == 0);
    // A range that starts before the region and reaches into it does.
    const PhysRange straddle{MB + 8 * F - 1, 2};
    CHECK(Pass(map, 2, &straddle, 1).stats.kept_regions == 1);
}

void test_full_table() {
    const Region map[] = {{MB - F, 2 * F, RECLAIM}, {MB + 8 * F, F, ACPI}};
    const Pass pass(map, 2, nullptr, 0, 2); // no room to split
    CHECK(pass.count == 2 && pass.stats.kept_regions == 1);
    CHECK(pass.released_count == 0);
}

void test_second_pass() {
    const Region map[] = {{0, F, RECLAIM}, {MB - F, 3 * F, RECLAIM}};
    const Pass first(map, 2);
    const Pass second(first.out, first.count);
    CHECK(second.released_count == 0 && second.stats.bytes == 0);
    CHECK(second.count == first.count);
    for (size_t i = 0; i < first.count; ++i) {
        CHECK(second.region(i, first.out[i].base, first.out[i].length,
                            first.out[i].type));
    }
}

// The real PMM over a pretend machine whose HHDM is a host buffer.
void test_pmm_reclaim() {
    static uint8_t bitmap_frame[F];
    const uint64_t saved = hhdm_offset();
    set_hhdm_offset(reinterpret_cast<uint64_t>(bitmap_frame) - MB);
    memory_map_reset();
    memory_map_add({MB, 8 * F, USE});
    memory_map_add({MB + 8 * F, 4 * F, RECLAIM});
    memory_map_add({MB + 16 * F, 2 * F, RECLAIM});
    CHECK(pmm_init());
    const uint64_t before = pmm_stats().free_frames;

    const PhysRange needed{MB + 16 * F, 1};
    const ReclaimStats first = pmm_reclaim_bootloader(&needed, 1);
    CHECK(first.bytes == 4 * F && first.kept_regions == 1);
    CHECK(pmm_stats().free_frames == before + 4);
    CHECK(pmm_stats().usable_frames == 12);
    CHECK(memory_map_usable_bytes() == 12 * F);
    CHECK(pmm_is_allocated(MB + 16 * F));
    CHECK(pmm_reclaimed_bytes() == 4 * F);

    // Take everything, then reclaim again: allocations must stay allocated.
    uint64_t phys = 0;
    while (pmm_alloc_frame(phys)) {
    }
    const ReclaimStats second = pmm_reclaim_bootloader(&needed, 1);
    CHECK(second.bytes == 0 && second.kept_regions == 1);
    CHECK(pmm_stats().free_frames == 0 && pmm_is_allocated(MB + 8 * F));
    CHECK(pmm_reclaimed_bytes() == 4 * F);

    memory_map_reset();
    CHECK(!pmm_init()); // leaves the PMM unready for later tests
    set_hhdm_offset(saved);
}

} // namespace

/* --- Public API --- */

void test_reclaim() {
    test_several_regions();
    test_unaligned_edges();
    test_low_memory();
    test_needed_region();
    test_full_table();
    test_second_pass();
    test_pmm_reclaim();
}
