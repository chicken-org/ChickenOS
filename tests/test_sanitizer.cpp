/**
 * @file    tests/test_sanitizer.cpp
 * @brief   Tests for the memory map sanitizer.
 * @usage   Part of `make test`.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/sanitizer.h>

#include "test.h"

using namespace chicken::memory;

namespace {

/* --- Internal Constants --- */

constexpr RegionType USABLE = RegionType::Usable;
constexpr RegionType RESERVED = RegionType::Reserved;
constexpr RegionType RECLAIM = RegionType::BootloaderReclaimable;
constexpr RegionType ACPI = RegionType::AcpiReclaimable;
constexpr RegionType NVS = RegionType::AcpiNvs;
constexpr RegionType BAD = RegionType::BadMemory;
constexpr RegionType KERNEL = RegionType::ExecutableAndModules;
constexpr RegionType FB = RegionType::Framebuffer;
constexpr RegionType MAPPED = RegionType::ReservedMapped;
constexpr uint64_t TOP_PAGE = 0xFFFFFFFFFFFFF000ull;

/* --- Private Helpers --- */

struct Result {
    Region out[MEMORY_MAP_CAPACITY];
    size_t count;
    SanitizeStats stats;
};

/** Sanitize and verify the invariant, which must hold for every input. */
template <size_t N>
Result run(const Region (&in)[N]) {
    static Result r;
    r.count = sanitize_regions(in, N, r.out, MEMORY_MAP_CAPACITY, r.stats);
    CHECK(regions_are_sanitized(r.out, r.count));
    CHECK(r.stats.raw_count == N);
    CHECK(r.stats.final_count == r.count);
    return r;
}

template <size_t N>
bool equals(const Result& r, const Region (&expected)[N]) {
    if (r.count != N) {
        return false;
    }
    for (size_t i = 0; i < N; ++i) {
        if (r.out[i].base != expected[i].base || r.out[i].length != expected[i].length ||
            r.out[i].type != expected[i].type) {
            return false;
        }
    }
    return true;
}

void test_basics() {
    Region none[1];
    SanitizeStats stats;
    CHECK(sanitize_regions(nullptr, 0, none, 1, stats) == 0);
    CHECK(stats.raw_count == 0 && stats.final_count == 0 && stats.dropped_count == 0);

    const Region single[] = {{0x1000, 0x3000, USABLE}};
    CHECK(equals(run(single), single));

    const Region unsorted[] = {
        {0x9000, 0x1000, USABLE}, {0x1000, 0x1000, RESERVED}, {0x5000, 0x1000, NVS}};
    const Region sorted[] = {
        {0x1000, 0x1000, RESERVED}, {0x5000, 0x1000, NVS}, {0x9000, 0x1000, USABLE}};
    CHECK(equals(run(unsorted), sorted));

    const Region empty[] = {{0x1000, 0, RESERVED}, {0x2000, 0, USABLE}};
    CHECK(run(empty).count == 0);
}

void test_merge() {
    const Region same[] = {
        {0x3000, 0x1000, USABLE}, {0x1000, 0x2000, USABLE}, {0x4000, 0x1000, USABLE}};
    const Region merged[] = {{0x1000, 0x4000, USABLE}};
    const Result r = run(same);
    CHECK(equals(r, merged));
    CHECK(r.stats.merged_count == 2 && r.stats.overlaps_resolved == 0);

    const Region different[] = {{0x1000, 0x1000, USABLE}, {0x2000, 0x1000, RECLAIM}};
    CHECK(equals(run(different), different));
    CHECK(run(different).stats.merged_count == 0);

    const Region gap[] = {{0x1000, 0x1000, USABLE}, {0x3000, 0x1000, USABLE}};
    CHECK(equals(run(gap), gap));

    // Splitting one input and joining its own pieces is not a merge.
    const Region covered[] = {{0x2000, 0x1000, USABLE}, {0x1000, 0x4000, RESERVED}};
    CHECK(run(covered).stats.merged_count == 0);
    const Region nested[] = {{0x2000, 0x1000, USABLE}, {0x1000, 0x4000, USABLE}};
    const Region whole[] = {{0x1000, 0x4000, USABLE}};
    CHECK(equals(run(nested), whole));
}

void test_overlaps() {
    const Region inside[] = {{0x2000, 0x1000, USABLE}, {0x1000, 0x4000, RESERVED}};
    const Region reserved_only[] = {{0x1000, 0x4000, RESERVED}};
    const Result r = run(inside);
    CHECK(equals(r, reserved_only));
    CHECK(r.stats.overlaps_resolved == 1);

    const Region split[] = {{0x1000, 0x5000, USABLE}, {0x3000, 0x1000, RESERVED}};
    const Region three[] = {
        {0x1000, 0x2000, USABLE}, {0x3000, 0x1000, RESERVED}, {0x4000, 0x2000, USABLE}};
    CHECK(equals(run(split), three));

    const Region left[] = {{0x2000, 0x4000, USABLE}, {0x1000, 0x2000, KERNEL}};
    const Region left_out[] = {{0x1000, 0x2000, KERNEL}, {0x3000, 0x3000, USABLE}};
    CHECK(equals(run(left), left_out));

    const Region right[] = {{0x1000, 0x4000, USABLE}, {0x4000, 0x3000, FB}};
    const Region right_out[] = {{0x1000, 0x3000, USABLE}, {0x4000, 0x3000, FB}};
    CHECK(equals(run(right), right_out));

    const Region bad[] = {{0x1000, 0x3000, RESERVED}, {0x3000, 0x2000, BAD}};
    const Region bad_out[] = {{0x1000, 0x2000, RESERVED}, {0x3000, 0x2000, BAD}};
    CHECK(equals(run(bad), bad_out));

    const Region reclaim[] = {{0x1000, 0x3000, RECLAIM}, {0x2000, 0x3000, ACPI}};
    const Region reclaim_out[] = {{0x1000, 0x1000, RECLAIM}, {0x2000, 0x3000, ACPI}};
    CHECK(equals(run(reclaim), reclaim_out));

    // Identical bounds: every adjacent pair of the priority list, both orders.
    const RegionType order[] = {BAD, RESERVED, NVS, MAPPED, FB, KERNEL, ACPI, RECLAIM,
                                USABLE};
    for (size_t high = 0; high < 9; ++high) {
        for (size_t low = high + 1; low < 9; ++low) {
            const Region a[] = {{0x1000, 0x1000, order[high]}, {0x1000, 0x1000, order[low]}};
            const Region b[] = {a[1], a[0]};
            const Region want[] = {a[0]};
            CHECK(equals(run(a), want));
            CHECK(equals(run(b), want));
        }
    }
}

void test_alignment() {
    const Region shrink[] = {{0x1100, 0x2800, USABLE}}; // 0x1100..0x3900
    const Region shrunk[] = {{0x2000, 0x1000, USABLE}};
    CHECK(equals(run(shrink), shrunk));

    const Region tiny[] = {{0x1100, 0xE00, USABLE}, {0x5001, 0x1FFE, RECLAIM}};
    CHECK(run(tiny).count == 0);

    const Region grow[] = {{0x1800, 0x100, RESERVED}};
    const Region grown[] = {{0x1000, 0x1000, RESERVED}};
    CHECK(equals(run(grow), grown));

    const Region carve[] = {{0, 0x4000, USABLE}, {0x1800, 0x100, RESERVED}};
    const Region carved[] = {
        {0, 0x1000, USABLE}, {0x1000, 0x1000, RESERVED}, {0x2000, 0x2000, USABLE}};
    CHECK(equals(run(carve), carved));

    const Region byte[] = {{0, 0x3000, USABLE}, {0x1FFF, 2, NVS}}; // straddles
    const Region straddled[] = {{0, 0x1000, USABLE}, {0x1000, 0x2000, NVS}};
    CHECK(equals(run(byte), straddled));
}

void test_top_of_memory() {
    // The top page cannot be described in full, so Usable gives it up.
    const Region usable[] = {{TOP_PAGE, 0x1000, USABLE}};
    CHECK(run(usable).count == 0);
    const Region huge[] = {{TOP_PAGE - 0x2000, UINT64_MAX, USABLE}};
    const Region kept[] = {{TOP_PAGE - 0x2000, 0x2000, USABLE}};
    CHECK(equals(run(huge), kept));

    const Region reserved[] = {{TOP_PAGE, UINT64_MAX, RESERVED}};
    const Region clamped[] = {{TOP_PAGE, 0xFFF, RESERVED}};
    CHECK(equals(run(reserved), clamped));

    const Region final_byte[] = {{UINT64_MAX, 1, RESERVED}};
    CHECK(equals(run(final_byte), clamped));
    const Region final_usable[] = {{UINT64_MAX, 1, USABLE}};
    CHECK(run(final_usable).count == 0);

    const Region everything[] = {{0, UINT64_MAX, RESERVED}, {0, UINT64_MAX, USABLE}};
    const Region all[] = {{0, UINT64_MAX, RESERVED}};
    CHECK(equals(run(everything), all));
    CHECK(equals(run(all), all)); // stable when run again

    const Region last_byte[] = {{0, UINT64_MAX, USABLE}, {UINT64_MAX - 1, 1, RESERVED}};
    const Region around[] = {{0, TOP_PAGE, USABLE}, {TOP_PAGE, 0xFFF, RESERVED}};
    CHECK(equals(run(last_byte), around));
}

void test_capacity() {
    // Three holes turn one region into seven; only four slots, plus a guard.
    const Region in[] = {{0, 0x10000, USABLE},
                         {0x2000, 0x1000, RESERVED},
                         {0x5000, 0x1000, RESERVED},
                         {0x8000, 0x1000, RESERVED}};
    Region out[5];
    out[4] = {0x1234, 0x5678, BAD};
    SanitizeStats stats;
    CHECK(sanitize_regions(in, 4, out, 4, stats) == 4);
    CHECK(stats.final_count == 4 && stats.dropped_count == 3);
    CHECK(regions_are_sanitized(out, 4));
    CHECK(out[3].base == 0x5000 && out[3].length == 0x1000);
    CHECK(out[4].base == 0x1234 && out[4].length == 0x5678);
    CHECK(sanitize_regions(in, 4, out, 0, stats) == 0);
    CHECK(stats.dropped_count == 7);

    // A dropped region built from several pieces counts once.
    const Region pieces[] = {{0, 0x1000, BAD}, {0x2000, 0x1000, USABLE},
                             {0x3000, 0x1000, USABLE}};
    CHECK(sanitize_regions(pieces, 3, out, 1, stats) == 1);
    CHECK(stats.dropped_count == 1);

    static Region many[MEMORY_MAP_CAPACITY + 5];
    static Region big[MEMORY_MAP_CAPACITY];
    for (size_t i = 0; i < MEMORY_MAP_CAPACITY + 5; ++i) {
        many[i] = {i * 0x2000, 0x1000, USABLE};
    }
    CHECK(sanitize_regions(many, MEMORY_MAP_CAPACITY + 5, big, MEMORY_MAP_CAPACITY,
                           stats) == MEMORY_MAP_CAPACITY);
    CHECK(stats.dropped_count == 5);
}

void test_invariant_checker() {
    const Region overlap[] = {{0x1000, 0x2000, USABLE}, {0x2000, 0x1000, USABLE}};
    const Region unsorted[] = {{0x2000, 0x1000, USABLE}, {0x1000, 0x1000, USABLE}};
    const Region unaligned[] = {{0x1001, 0x0FFF, USABLE}};
    const Region ragged[] = {{0x1000, 0x1001, USABLE}};
    const Region empty[] = {{0x1000, 0, USABLE}};
    CHECK(!regions_are_sanitized(overlap, 2));
    CHECK(!regions_are_sanitized(unsorted, 2));
    CHECK(!regions_are_sanitized(unaligned, 1));
    CHECK(!regions_are_sanitized(ragged, 1));
    CHECK(!regions_are_sanitized(empty, 1));
}

/** Compare random maps with a page-by-page reference. */
void test_random_maps() {
    constexpr size_t PAGES = 64;
    constexpr size_t INPUTS = 12;
    const RegionType by_rank[] = {USABLE, RECLAIM, ACPI, KERNEL, FB, MAPPED, NVS,
                                  RESERVED, BAD};
    uint32_t seed = 0x1234567;
    const auto random = [&](uint32_t limit) {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return seed % limit;
    };
    int mismatches = 0;
    for (int round = 0; round < 3000; ++round) {
        Region in[INPUTS];
        int expected[PAGES]; // rank of the winning type, -1 for a hole
        for (size_t page = 0; page < PAGES; ++page) {
            expected[page] = -1;
        }
        for (size_t i = 0; i < INPUTS; ++i) {
            const uint32_t rank = random(9);
            // Unaligned half of the time.
            const uint64_t base = random(56) * 4096 + (random(2) != 0 ? random(4096) : 0);
            const uint64_t length = 1 + random(8 * 4096);
            in[i] = {base, length, by_rank[rank]};
            for (size_t page = 0; page < PAGES; ++page) {
                const uint64_t low = page * 4096;
                const uint64_t high = low + 4096;
                const bool claims = rank <= 1 ? base <= low && base + length >= high
                                              : base < high && base + length > low;
                if (claims && static_cast<int>(rank) > expected[page]) {
                    expected[page] = static_cast<int>(rank);
                }
            }
        }
        Region out[MEMORY_MAP_CAPACITY];
        SanitizeStats stats;
        const size_t count =
            sanitize_regions(in, INPUTS, out, MEMORY_MAP_CAPACITY, stats);
        mismatches += !regions_are_sanitized(out, count);
        for (size_t i = 1; i < count; ++i) { // nothing left to merge
            mismatches += out[i - 1].base + out[i - 1].length == out[i].base &&
                          out[i - 1].type == out[i].type;
        }
        for (size_t page = 0; page < PAGES; ++page) {
            int actual = -1;
            for (size_t i = 0; i < count; ++i) {
                if (page * 4096 >= out[i].base &&
                    page * 4096 < out[i].base + out[i].length) {
                    for (int rank = 0; rank < 9; ++rank) {
                        if (by_rank[rank] == out[i].type) {
                            actual = rank;
                        }
                    }
                }
            }
            mismatches += actual != expected[page];
        }
        // In place must give the same answer.
        Region same[MEMORY_MAP_CAPACITY];
        for (size_t i = 0; i < INPUTS; ++i) {
            same[i] = in[i];
        }
        mismatches +=
            sanitize_regions(same, INPUTS, same, MEMORY_MAP_CAPACITY, stats) != count;
        for (size_t i = 0; i < count; ++i) {
            mismatches += same[i].base != out[i].base ||
                          same[i].length != out[i].length || same[i].type != out[i].type;
        }
    }
    CHECK(mismatches == 0);
}

void test_table() {
    memory_map_reset();
    memory_map_add({0x3800, 0x100, RESERVED});
    memory_map_add({0x0, 0x8000, USABLE});
    memory_map_sanitize();
    CHECK(memory_map_is_sanitized());
    CHECK(memory_map_count() == 3);
    CHECK(memory_map_sanitize_stats().raw_count == 2);
    CHECK(memory_map_usable_bytes() == 0x7000);

    // Drops while adding and drops while splitting share one total.
    memory_map_reset();
    CHECK(memory_map_sanitize_stats().raw_count == 0);
    memory_map_add({0, 0x10000000, USABLE});
    for (size_t i = 1; i < MEMORY_MAP_CAPACITY + 2; ++i) {
        memory_map_add({i * 0x2000, 0x1000, RESERVED});
    }
    CHECK(memory_map_dropped() == 2);
    memory_map_sanitize();
    CHECK(memory_map_count() == MEMORY_MAP_CAPACITY);
    CHECK(memory_map_dropped() > 2);
    CHECK(memory_map_sanitize_stats().dropped_count == memory_map_dropped());
    CHECK(memory_map_is_sanitized());
    memory_map_reset();
}

} // namespace

/* --- Public API --- */

void test_sanitizer() {
    test_basics();
    test_merge();
    test_overlaps();
    test_alignment();
    test_top_of_memory();
    test_capacity();
    test_invariant_checker();
    test_random_maps();
    test_table();
}
