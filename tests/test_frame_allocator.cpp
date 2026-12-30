/**
 * @file    tests/test_frame_allocator.cpp
 * @brief   Tests for the frame allocator, the PMM wrapper and the early pool.
 * @usage   Part of `make test`.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/early_allocator.h>
#include <chicken/memory/hhdm.h>
#include <chicken/memory/pmm.h>

#include "test.h"

using namespace chicken::memory;

namespace {

/* --- Internal Constants --- */

constexpr uint64_t F = FRAME_SIZE;
constexpr uint64_t LOW = LOW_MEMORY_LIMIT / FRAME_SIZE; // 256 frames
/** Tests place the bitmap in the first frame above 1 MiB. */
constexpr uint64_t BITMAP = LOW_MEMORY_LIMIT;

/* --- Private Helpers --- */

/** An allocator with an exactly sized bitmap, so ASan sees any overrun. */
struct Machine {
    uint8_t* bitmap;
    FrameAllocator frames;

    template <size_t N>
    Machine(uint64_t total, const Region (&map)[N])
        : bitmap(new uint8_t[bitmap_bytes_for(total)]) {
        frames.init(bitmap, total, BITMAP, map, N);
    }
    ~Machine() { delete[] bitmap; }
    Machine(const Machine&) = delete;
    Machine& operator=(const Machine&) = delete;

    uint64_t free() const { return frames.stats().free_frames; }
    bool balanced() const {
        const FrameStats s = frames.stats();
        return s.free_frames + s.used_frames == s.total_frames;
    }
};

Region usable(uint64_t first, uint64_t count) {
    return {first * F, count * F, RegionType::Usable};
}

void test_sizing() {
    CHECK(bitmap_bytes_for(0) == 0);
    CHECK(bitmap_bytes_for(1) == 1 && bitmap_bytes_for(7) == 1);
    CHECK(bitmap_bytes_for(8) == 1 && bitmap_bytes_for(9) == 2);
    CHECK(bitmap_bytes_for(65) == 9);
    CHECK(bitmap_bytes_for(UINT64_MAX) == (1ULL << 61)); // no wrap
    CHECK(bitmap_storage_for(1) == F && bitmap_storage_for(F * 8) == F);
    CHECK(bitmap_storage_for(F * 8 + 1) == 2 * F);

    const Region map[] = {usable(0, 100),
                          {200 * F, 50 * F, RegionType::BootloaderReclaimable},
                          {0xFD000000ull, 16 * F, RegionType::Framebuffer},
                          {1ULL << 40, 1ULL << 30, RegionType::Reserved}};
    CHECK(frames_to_track(map, 4) == 250);
    CHECK(frames_to_track(map, 1) == 100);
    CHECK(frames_to_track(map + 2, 2) == 0);
    CHECK(frames_to_track(nullptr, 0) == 0);
}

void test_bitmap_home() {
    uint64_t phys = 0;
    const Region map[] = {usable(1, 100), usable(LOW - 4, 8), usable(1000, 50)};
    CHECK(find_bitmap_home(map, 3, F, phys) && phys == LOW_MEMORY_LIMIT); // straddles
    CHECK(find_bitmap_home(map, 3, 5 * F, phys) && phys == 1000 * F);
    CHECK(find_bitmap_home(map, 3, 60 * F, phys) && phys == F); // fallback
    CHECK(!find_bitmap_home(map, 3, 200 * F, phys));
    CHECK(!find_bitmap_home(map, 3, 0, phys));
    CHECK(!find_bitmap_home(map, 3, UINT64_MAX, phys));
    const Region zero[] = {usable(0, 4)};
    CHECK(find_bitmap_home(zero, 1, F, phys) && phys == F); // never frame 0
}

void test_tail_bits() {
    // Totals below 1 MiB: nothing is ever free, spare bits included.
    const uint64_t small[] = {1, 7, 8, 9, 65};
    for (const uint64_t total : small) {
        const Region map[] = {usable(0, 1000)};
        Machine m(total, map);
        uint64_t phys = 0;
        CHECK(m.free() == 0 && m.balanced() && !m.frames.alloc_frame(phys));
        for (uint64_t i = 0; i < bitmap_bytes_for(total); ++i) {
            CHECK(m.bitmap[i] == 0xFF);
        }
    }
    const uint64_t large[] = {257, 263, 264, 265, 321};
    for (const uint64_t total : large) {
        const Region map[] = {usable(0, 1000)}; // longer than the bitmap
        Machine m(total, map);
        CHECK(m.free() == total - LOW - 1);
        uint64_t phys = 0;
        uint64_t taken = 0;
        while (m.frames.alloc_frame(phys)) {
            CHECK(phys / F < total && phys % F == 0);
            ++taken;
        }
        CHECK(taken == total - LOW - 1 && m.balanced());
    }
}

void test_whitelist() {
    const Region map[] = {
        usable(0, 300),
        {300 * F, 2 * F, RegionType::Reserved},
        {302 * F, 2 * F, RegionType::BadMemory},
        {304 * F, 2 * F, RegionType::AcpiNvs},
        {306 * F, 2 * F, RegionType::AcpiReclaimable},
        {308 * F, 2 * F, RegionType::BootloaderReclaimable},
        {310 * F, 2 * F, RegionType::ExecutableAndModules},
        {312 * F, 2 * F, RegionType::Framebuffer},
        {314 * F, 2 * F, RegionType::ReservedMapped},
        usable(320, 8)}; // 316-319 is a gap
    Machine m(328, map);
    CHECK(m.frames.stats().usable_frames == 308);
    CHECK(m.free() == 300 - LOW - 1 + 8);
    for (uint64_t pfn = 0; pfn < 328; ++pfn) {
        const bool expect_free = (pfn > LOW && pfn < 300) || pfn >= 320;
        CHECK(m.frames.is_allocated(pfn * F) == !expect_free);
    }
    const FrameStats s = m.frames.stats();
    CHECK(s.total_frames == 328 && s.bitmap_bytes == 41 && s.bitmap_phys == BITMAP);
}

void test_exhaustion() {
    const Region map[] = {usable(0, 400)};
    Machine m(400, map);
    const uint64_t start = m.free();
    bool seen[400] = {};
    uint64_t phys = 0;
    uint64_t count = 0;
    while (m.frames.alloc_frame(phys)) {
        CHECK(phys % F == 0 && phys > BITMAP && !seen[phys / F]);
        seen[phys / F] = true;
        ++count;
    }
    CHECK(count == start && m.free() == 0);
    CHECK(!m.frames.alloc_frame(phys));
    // A frame freed behind and one ahead of the cursor are both found.
    CHECK(m.frames.free_frame(300 * F));
    CHECK(m.frames.alloc_frame(phys) && phys == 300 * F);
    CHECK(m.frames.free_frame(260 * F));
    CHECK(m.frames.alloc_frame(phys) && phys == 260 * F);
    CHECK(m.frames.free_frame(399 * F));
    CHECK(m.frames.alloc_frame(phys) && phys == 399 * F);
    CHECK(!m.frames.alloc_frame(phys) && m.balanced());
}

void test_free_rules() {
    const Region map[] = {usable(0, 400)};
    Machine m(400, map);
    uint64_t phys = 0;
    CHECK(m.frames.alloc_frame(phys));
    const uint64_t free = m.free();
    CHECK(!m.frames.free_frame(phys + 1));
    CHECK(!m.frames.free_frame(400 * F));
    CHECK(!m.frames.free_frame(UINT64_MAX & ~(F - 1)));
    CHECK(!m.frames.free_frame(0));      // below 1 MiB
    CHECK(!m.frames.free_frame(BITMAP)); // the bitmap itself
    CHECK(m.free() == free);
    CHECK(m.frames.free_frame(phys));
    CHECK(!m.frames.free_frame(phys)); // double free
    CHECK(m.free() == free + 1 && m.balanced());
    CHECK(m.frames.is_allocated(phys + 1));
    CHECK(m.frames.is_allocated(400 * F));
    CHECK(!m.frames.is_allocated(phys));
}

void test_contiguous() {
    const Region map[] = {usable(0, 400)};
    Machine m(400, map);
    uint64_t phys = 0;
    const uint64_t start = m.free(); // frames 257..399
    CHECK(!m.frames.alloc_contiguous(0, phys));
    CHECK(!m.frames.alloc_contiguous(401, phys));
    CHECK(!m.frames.alloc_contiguous(SIZE_MAX, phys));
    CHECK(m.frames.alloc_contiguous(20, phys) && phys == 257 * F); // spans bytes
    CHECK(m.free() == start - 20);
    CHECK(m.frames.free_contiguous(phys, 20) && m.free() == start);

    // Fragment into runs shorter than 11.
    for (uint64_t pfn = 267; pfn < 400; pfn += 11) {
        m.frames.reserve_range(pfn * F, F);
    }
    const uint64_t fragmented = m.free();
    uint8_t before[50];
    for (size_t i = 0; i < 50; ++i) {
        before[i] = m.bitmap[i];
    }
    CHECK(!m.frames.alloc_contiguous(11, phys));
    CHECK(m.free() == fragmented);
    for (size_t i = 0; i < 50; ++i) {
        CHECK(m.bitmap[i] == before[i]); // failure changes nothing
    }
    CHECK(m.frames.alloc_contiguous(10, phys) && phys == 257 * F);

    // All or nothing: one free frame in the range rejects the whole call.
    CHECK(m.frames.free_frame(260 * F));
    const uint64_t free = m.free();
    CHECK(!m.frames.free_contiguous(257 * F, 10) && m.free() == free);
    CHECK(m.frames.is_allocated(257 * F));
    CHECK(!m.frames.free_contiguous(257 * F, 0));
    CHECK(!m.frames.free_contiguous(257 * F + 1, 1));
    CHECK(!m.frames.free_contiguous(399 * F, 2));
    CHECK(!m.frames.free_contiguous(257 * F, SIZE_MAX));
    CHECK(!m.frames.free_contiguous(255 * F, 2)); // reaches below 1 MiB
    CHECK(m.free() == free && m.balanced());
}

void test_ranges() {
    const Region map[] = {usable(0, 400)};
    Machine m(400, map);
    const uint64_t start = m.free();
    m.frames.reserve_range(300 * F + 1, F); // touches two frames
    CHECK(m.free() == start - 2);
    m.frames.reserve_range(300 * F, 2 * F);
    CHECK(m.free() == start - 2); // idempotent
    m.frames.release_range(300 * F + 1, 2 * F - 1); // holds only frame 301
    CHECK(m.free() == start - 1 && m.frames.is_allocated(300 * F));
    m.frames.release_range(300 * F, F);
    m.frames.release_range(300 * F, F);
    CHECK(m.free() == start);
    m.frames.reserve_range(300 * F, 0);
    m.frames.release_range(300 * F, F - 1);
    CHECK(m.free() == start);

    m.frames.reserve_range(390 * F, UINT64_MAX); // clamps to the top
    CHECK(m.free() == start - 10);
    m.frames.release_range(390 * F, UINT64_MAX);
    CHECK(m.free() == start);
    m.frames.reserve_range(UINT64_MAX, UINT64_MAX);
    m.frames.release_range(UINT64_MAX, UINT64_MAX);
    CHECK(m.free() == start);
    m.frames.reserve_range(0, UINT64_MAX);
    CHECK(m.free() == 0 && m.balanced());
    m.frames.release_range(0, UINT64_MAX); // low memory and bitmap stay used
    CHECK(m.free() == start && m.balanced());
    CHECK(m.frames.is_allocated(0) && m.frames.is_allocated(BITMAP));

    FrameAllocator blank; // uninitialised: everything fails safely
    uint64_t phys = 0;
    CHECK(!blank.alloc_frame(phys) && !blank.free_frame(0));
    CHECK(!blank.alloc_contiguous(1, phys) && blank.is_allocated(0));
    blank.reserve_range(0, F);
    blank.release_range(0, F);
    CHECK(blank.stats().total_frames == 0);
}

/** Random operations against one bool per frame. */
void test_differential() {
    constexpr uint64_t TOTAL = 901;
    const Region map[] = {usable(0, 400),
                          {400 * F, 50 * F, RegionType::Reserved},
                          usable(450, TOTAL - 450)};
    Machine m(TOTAL, map);
    bool used[TOTAL];
    for (uint64_t pfn = 0; pfn < TOTAL; ++pfn) {
        used[pfn] = pfn <= LOW || (pfn >= 400 && pfn < 450);
    }
    const auto guarded = [](uint64_t pfn) { return pfn <= LOW; }; // low + bitmap
    uint32_t seed = 0xC41CCE;
    const auto random = [&](uint32_t limit) {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return seed % limit;
    };
    int mismatches = 0;
    for (int step = 0; step < 20000; ++step) {
        const uint32_t op = random(6);
        const uint64_t pfn = random(TOTAL + 20);
        const uint64_t phys = pfn * F + (random(10) == 0 ? 1 : 0);
        const size_t count = random(24);
        uint64_t out = 0;
        if (op == 0) {
            bool any = false;
            for (uint64_t i = 0; i < TOTAL; ++i) {
                any = any || !used[i];
            }
            const bool got = m.frames.alloc_frame(out);
            mismatches += got != any;
            if (got) {
                mismatches += out % F != 0 || out / F >= TOTAL || used[out / F];
                used[out / F] = true;
            }
        } else if (op == 1 || op == 3) {
            const size_t n = op == 1 ? 1 : count;
            bool expect = phys % F == 0 && n != 0 && pfn + n <= TOTAL;
            for (uint64_t i = pfn; expect && i < pfn + n; ++i) {
                expect = used[i] && !guarded(i);
            }
            const bool got = op == 1 ? m.frames.free_frame(phys)
                                     : m.frames.free_contiguous(phys, n);
            mismatches += got != expect;
            for (uint64_t i = pfn; expect && i < pfn + n; ++i) {
                used[i] = false;
            }
        } else if (op == 2) {
            uint64_t first = TOTAL; // first fit
            uint64_t run = 0;
            for (uint64_t i = 0; count != 0 && i < TOTAL && first == TOTAL; ++i) {
                run = used[i] ? 0 : run + 1;
                if (run == count) {
                    first = i + 1 - count;
                }
            }
            const bool got = m.frames.alloc_contiguous(count, out);
            mismatches += got != (first != TOTAL);
            if (got) {
                mismatches += out != first * F;
                for (uint64_t i = first; i < first + count && i < TOTAL; ++i) {
                    used[i] = true;
                }
            }
        } else {
            const uint64_t base = pfn * F + random(F);
            const uint64_t length = random(12 * F);
            for (uint64_t i = 0; i < TOTAL; ++i) {
                const uint64_t low = i * F;
                if (op == 4 && length != 0 && base < low + F && base + length > low) {
                    used[i] = true;
                } else if (op == 5 && base <= low && base + length >= low + F &&
                           !guarded(i)) {
                    used[i] = false;
                }
            }
            if (op == 4) {
                m.frames.reserve_range(base, length);
            } else {
                m.frames.release_range(base, length);
            }
        }
        uint64_t free = 0;
        for (uint64_t i = 0; i < TOTAL; ++i) {
            mismatches += m.frames.is_allocated(i * F) != used[i];
            free += !used[i];
        }
        mismatches += m.free() != free || !m.balanced();
    }
    CHECK(mismatches == 0);
}

void test_pmm_and_pool() {
    // "Physical" 1 MiB upward maps onto this buffer.
    alignas(4096) static unsigned char ram[300 * 4096];
    set_hhdm_offset(reinterpret_cast<uint64_t>(ram) - LOW_MEMORY_LIMIT);

    memory_map_reset();
    CHECK(!pmm_init() && !pmm_ready() && pmm_stats().total_frames == 0);
    CHECK(!early_allocator_init() && early_allocator_total_bytes() == 0);

    // Small machine: 64 frames, one for the bitmap, so the pool falls back to 16.
    memory_map_add(usable(LOW, 64));
    memory_map_sanitize();
    CHECK(pmm_init() && pmm_ready());
    CHECK(pmm_stats().total_frames == LOW + 64 && pmm_stats().free_frames == 63);
    CHECK(early_allocator_init());
    CHECK(early_allocator_total_bytes() == 16 * F);
    CHECK(pmm_stats().free_frames == 47);
    void* block = early_allocate(16 * F, 16);
    CHECK(block == ram + F); // right after the bitmap
    for (uint64_t i = 0; i < 16; ++i) {
        CHECK(pmm_is_allocated(virt_to_phys(block) + i * F));
    }
    uint64_t phys = 0;
    ram[17 * F] = 0xAA;
    CHECK(pmm_alloc_zeroed_frame(phys) && phys == LOW_MEMORY_LIMIT + 17 * F);
    CHECK(ram[17 * F] == 0);
    CHECK(pmm_free_frame(phys));
    while (pmm_alloc_frame(phys)) { // nothing may come from the pool
        CHECK(phys >= LOW_MEMORY_LIMIT + 17 * F);
    }
    CHECK(!pmm_alloc_zeroed_frame(phys) && !pmm_alloc_contiguous(1, phys));
    pmm_release_range(LOW_MEMORY_LIMIT + 20 * F, 2 * F);
    CHECK(pmm_stats().free_frames == 2);
    pmm_reserve_range(LOW_MEMORY_LIMIT + 20 * F, F);
    CHECK(pmm_free_contiguous(LOW_MEMORY_LIMIT + 22 * F, 2));
    CHECK(pmm_stats().free_frames == 3);

    // Big enough for the full 1 MiB pool.
    memory_map_reset();
    memory_map_add(usable(LOW, 300));
    memory_map_sanitize();
    CHECK(pmm_init() && early_allocator_init());
    CHECK(early_allocator_total_bytes() == 256 * F);
    CHECK(pmm_stats().free_frames == 300 - 1 - 256);
    memory_map_reset();
}

} // namespace

/* --- Public API --- */

void test_frame_allocator() {
    test_sizing();
    test_bitmap_home();
    test_tail_bits();
    test_whitelist();
    test_exhaustion();
    test_free_rules();
    test_contiguous();
    test_ranges();
    test_differential();
    test_pmm_and_pool();
}
