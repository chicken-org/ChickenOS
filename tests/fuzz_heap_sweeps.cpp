/**
 * @file    tests/fuzz_heap_sweeps.cpp
 * @brief   Exhaustive passes: every header bit, every kind of forged field and
 *          a growth failure at every page and frame.
 * @usage   Runs once at the start of `make fuzz`.
 *
 * Copyright (c) 2026 Muhammad Nouraei.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <sanitizer/asan_interface.h>
#include <string.h>

#include "fuzz_heap.h"

namespace fuzz {

namespace {

uint8_t* payload(uint64_t block) { return window() + block + HEAP_HEADER_SIZE; }

uint8_t* take(Heap& heap, size_t size, size_t alignment = 16) {
    HeapError error = HeapError::Ok;
    void* out = heap.allocate(size, alignment, error);
    REQUIRE(out != nullptr && error == HeapError::Ok);
    return static_cast<uint8_t*>(out);
}

/** The request whose block is exactly `block` bytes. */
constexpr size_t fill(size_t block) { return block - HEAP_HEADER_SIZE - HEAP_TAIL_MIN; }

std::vector<uint8_t> snapshot(size_t bytes) {
    return std::vector<uint8_t>(window(), window() + bytes);
}

/* --- Corruption --- */

/**
 * Damage is in place: every call that reads the damaged block must say so and
 * change nothing. With HEAP_PARANOID that is every walk past it.
 */
void expect_corrupt(Arena& arena, const Layout& layout, size_t victim) {
    const size_t mapped = arena.mapped_pages * PAGE;
    const std::vector<uint8_t> before = snapshot(mapped);
    HeapStats stats{};
    REQUIRE(arena.heap.check(stats) == HeapError::CorruptHeader);
#ifdef HEAP_PARANOID
    const bool walks = true;
    const size_t end = layout.blocks.size();
#else
    const bool walks = false;
    // The victim and its two neighbours are all that read it.
    const size_t end = victim + 2 < layout.blocks.size() ? victim + 2
                                                         : layout.blocks.size();
#endif
    const bool last = victim + 1 == layout.blocks.size();
    if (walks || last) {
        HeapError error = HeapError::Ok;
        REQUIRE(arena.heap.allocate(mapped, 16, error) == nullptr);
        REQUIRE(error == HeapError::CorruptHeader);
        REQUIRE(arena.heap.free(window() + mapped - 16) == HeapError::CorruptHeader);
    }
    for (size_t i = victim == 0 ? 0 : victim - 1; i < end; ++i) {
        // free() of a free neighbour answers without reading past it.
        if (i != victim && !walks && layout.blocks[i].state != USED) {
            continue;
        }
        if (walks && i + 1 == victim && layout.blocks[i].state != USED) {
            continue;
        }
        REQUIRE(arena.heap.free(payload(layout.blocks[i].offset)) ==
                HeapError::CorruptHeader);
    }
    REQUIRE(memcmp(before.data(), window(), mapped) == 0);
}

/** Used, free, used-after-free and last blocks; the last one used or free. */
void build_corruptible(Arena& arena, bool used_last) {
    arena.reset(WINDOW);
    uint8_t* a = take(arena.heap, fill(96));
    uint8_t* b = take(arena.heap, fill(160));
    take(arena.heap, fill(64));
    if (used_last) {
        take(arena.heap, fill(HEAP_GROW_STEP - 96 - 160 - 64));
    }
    REQUIRE(arena.heap.free(b) == HeapError::Ok);
    REQUIRE(a == payload(0));
}

uint64_t sweep_headers(bool used_last) {
    Arena arena;
    build_corruptible(arena, used_last);
    const size_t mapped = arena.mapped_pages * PAGE;
    Layout layout;
    layout.read(mapped);
    REQUIRE(layout.blocks.size() == 4);
    REQUIRE(layout.blocks.back().state == (used_last ? USED : FREE));

    uint64_t cases = 0;
    for (size_t victim = 0; victim < layout.blocks.size(); ++victim) {
        const Block b = layout.blocks[victim];
        uint64_t saved[4];
        memcpy(saved, window() + b.offset, 32);
        const auto run = [&] {
            expect_corrupt(arena, layout, victim);
            memcpy(window() + b.offset, saved, 32);
            HeapStats stats{};
            REQUIRE(arena.heap.check(stats) == HeapError::Ok);
            ++cases;
            ++g_at.op;
        };
        for (unsigned bit = 0; bit < 256; ++bit) {
            window()[b.offset + bit / 8] ^= static_cast<uint8_t>(1 << bit % 8);
            run();
        }

        // The check is right here, so only the field rules can object.
        const uint64_t left = mapped - b.offset;
        const uint64_t sizes[] = {0,         16,        32,
                                  b.size + 1, b.size + 8, left + 16,
                                  left + PAGE, 1ull << 40, ~uint64_t{0} - 15};
        for (const uint64_t size : sizes) {
            forge(b.offset, size, b.requested, b.state);
            run();
        }
        // A size that leaves a partial header just below the mapped end.
        for (const uint64_t short_by : {uint64_t{16}, uint64_t{32}}) {
            if (left >= short_by + HEAP_MIN_BLOCK) {
                forge(b.offset, left - short_by, b.requested, b.state);
                run();
            }
        }
        const uint64_t too_long = b.size - HEAP_HEADER_SIZE - HEAP_TAIL_MIN + 1;
        const uint64_t lengths[] = {b.state == USED ? 0u : 1u, too_long, b.size,
                                    ~uint64_t{0}};
        for (const uint64_t requested : lengths) {
            // A free block must have no length at all, a used one 1..room.
            if (b.state == USED || requested != 0) {
                forge(b.offset, b.size, requested, b.state);
                run();
            }
        }
        const uint64_t states[] = {0, MERGED, USED ^ 1, ~uint64_t{0}};
        for (const uint64_t state : states) {
            forge(b.offset, b.size, b.requested, state);
            run();
        }
    }
    return cases;
}

#ifndef HEAP_PARANOID
/**
 * Every bit of the index in turn. check() must notice, no call may read past the
 * mapped end, and no call may hand out memory that is in use.
 */
uint64_t sweep_index() {
    Arena arena;
    build_corruptible(arena, false);
    const size_t mapped = arena.mapped_pages * PAGE;
    Layout layout;
    layout.read(mapped);
    const size_t bitmap = WINDOW + PAGE;
    const size_t leaves = bitmap + HeapIndex::bitmap_bytes(WINDOW);
    const size_t ranges[][2] = {{bitmap, mapped / 16}, // one bit per granule
                                {leaves, mapped / PAGE * 32}};
    uint64_t cases = 0;
    for (const auto& range : ranges) {
        for (size_t bit = 0; bit < range[1]; ++bit, ++g_at.op, ++cases) {
            const auto flip = [&] {
                window()[range[0] + bit / 8] ^= static_cast<uint8_t>(1 << bit % 8);
            };
            flip();
            HeapStats stats{};
            REQUIRE(arena.heap.check(stats) == HeapError::CorruptHeader);
            flip();

            // Each operation on a fresh copy, since a success changes the heap.
            for (size_t i = 0; i <= layout.blocks.size(); ++i) {
                build_corruptible(arena, false);
                flip();
                const std::vector<uint8_t> before = snapshot(mapped);
                if (i < layout.blocks.size()) {
                    const HeapError got =
                        arena.heap.free(payload(layout.blocks[i].offset));
                    if (got == HeapError::CorruptHeader) {
                        REQUIRE(memcmp(before.data(), window(), mapped) == 0);
                    } else {
                        REQUIRE(got == (layout.blocks[i].state == USED
                                            ? HeapError::Ok
                                            : HeapError::DoubleFree));
                    }
                } else {
                    HeapError error = HeapError::Ok;
                    const auto* got = static_cast<uint8_t*>(
                        arena.heap.allocate(100, 16, error));
                    if (got == nullptr) {
                        REQUIRE(error == HeapError::CorruptHeader);
                    } else {
                        for (const Block& b : layout.blocks) {
                            REQUIRE(b.state != USED ||
                                    got + 100 <= window() + b.offset ||
                                    got - 32 >= window() + b.offset + b.size);
                        }
                    }
                }
            }
            // A stray pointer beside the damage, which has to search for it.
            if (range[0] == bitmap) {
                build_corruptible(arena, false);
                flip();
                const std::vector<uint8_t> before = snapshot(mapped);
                const size_t past = bit * 16 + 32;
                const HeapError got = arena.heap.free(
                    window() + (past < mapped ? past : mapped - 16));
                REQUIRE(got != HeapError::Ok);
                REQUIRE(memcmp(before.data(), window(), mapped) == 0);
            }
            build_corruptible(arena, false);
        }
    }
    return cases;
}
#endif

/** A header absorbed by a neighbour is stale data, not part of the heap. */
uint64_t sweep_merged() {
    Arena arena;
    arena.reset(WINDOW);
    take(arena.heap, fill(96));
    uint8_t* b = take(arena.heap, fill(96));
    uint8_t* c = take(arena.heap, fill(96));
    take(arena.heap, fill(96));
    REQUIRE(arena.heap.free(b) == HeapError::Ok);
    REQUIRE(arena.heap.free(c) == HeapError::Ok); // c's header is now inside b
    uint8_t* header = c - HEAP_HEADER_SIZE;
    uint64_t cases = 0;
    for (unsigned bit = 0; bit < 256; ++bit, ++g_at.op, ++cases) {
        header[bit / 8] ^= static_cast<uint8_t>(1 << bit % 8);
        HeapStats stats{};
        REQUIRE(arena.heap.check(stats) == HeapError::Ok);
        REQUIRE(arena.heap.free(c) == HeapError::NotAllocation);
        header[bit / 8] ^= static_cast<uint8_t>(1 << bit % 8);
        REQUIRE(arena.heap.free(c) == HeapError::DoubleFree);
    }
    return cases;
}

/* --- Growth failures over the plain backing --- */

/** Leave the heap in one of a few shapes before the request that must grow. */
void shape(Arena& arena, int which) {
    arena.reset(WINDOW);
    if (which == 0) {
        return; // empty
    }
    uint8_t* blocks[40];
    for (size_t i = 0; i < 40; ++i) {
        blocks[i] = take(arena.heap, 100 + i * 37, i % 5 == 0 ? 256 : 16);
    }
    for (size_t i = 0; i < 40; i += 2) {
        REQUIRE(arena.heap.free(blocks[i]) == HeapError::Ok);
    }
    if (which == 2) { // no free block at the end
        Layout layout;
        layout.read(arena.mapped_pages * PAGE);
        take(arena.heap, layout.blocks.back().size - HEAP_HEADER_SIZE - HEAP_TAIL_MIN);
    }
}

uint64_t sweep_pages() {
    const size_t requests[][2] = {{1, 16},           {3000, 4096},
                                  {4 * PAGE + 100, 16}, {20 * PAGE, 16},
                                  {100, 1 << 17},    {70000, 64}};
    uint64_t cases = 0;
    Arena arena;
    Layout layout;
    for (int which = 0; which < 3; ++which) {
        for (const auto& r : requests) {
            shape(arena, which);
            const size_t before = arena.mapped_pages;
            layout.read(before * PAGE);
            const Placement want =
                place(layout, before * PAGE, WINDOW, r[0], r[1]);
            REQUIRE(want.fits);
            if (!want.grows) {
                continue;
            }
            for (size_t extra = 0; extra <= want.step / PAGE; ++extra, ++g_at.op) {
                shape(arena, which);
                const std::vector<uint8_t> saved = snapshot(before * PAGE);
                arena.page_limit = before + extra;
                HeapError error = HeapError::Ok;
                void* got = arena.heap.allocate(r[0], r[1], error);
                REQUIRE(error == HeapError::Ok);
                if (extra < want.least / PAGE) {
                    REQUIRE(got == nullptr && arena.mapped_pages == before);
                    REQUIRE(saved.empty() ||
                            memcmp(saved.data(), window(), saved.size()) == 0);
                } else {
                    REQUIRE(got == window() + want.payload);
                    REQUIRE(arena.mapped_pages ==
                            before + (extra < want.step / PAGE ? want.least
                                                               : want.step) / PAGE);
                }
                HeapStats stats{};
                REQUIRE(arena.heap.check(stats) == HeapError::Ok);
                REQUIRE(arena.heap.mapped_bytes() == arena.mapped_pages * PAGE);
                ++cases;
            }
        }
    }
    return cases;
}

/* --- Growth failures through real page tables --- */

constexpr size_t FRAMES = MEMORY / PAGE + 16;

/** Pretend physical memory for tables and heap pages. */
struct Frames {
    alignas(HEAP_PAGE_SIZE) uint64_t memory[FRAMES][512];
    bool used[FRAMES];
    size_t in_use;
    size_t budget; /**< Allocations that may still succeed. */
    size_t next;   /**< Where the last search stopped. */
    PageTableOps ops{this, take_frame, give, reach};
    uint64_t root;

    void reset() {
        memset(used, 0, sizeof(used));
        in_use = next = 0;
        budget = SIZE_MAX;
        REQUIRE(take_frame(this, root));
    }
    static bool take_frame(void* context, uint64_t& out) {
        auto& self = *static_cast<Frames*>(context);
        if (self.budget == 0) {
            return false;
        }
        for (size_t n = 0; n < FRAMES; ++n) {
            const size_t i = (self.next + n) % FRAMES;
            if (!self.used[i]) {
                --self.budget;
                self.used[i] = true;
                ++self.in_use;
                self.next = i + 1;
                memset(self.memory[i], 0, PAGE);
                out = (i + 1) * PAGE;
                return true;
            }
        }
        return false;
    }
    static void give(void* context, uint64_t phys) {
        auto& self = *static_cast<Frames*>(context);
        REQUIRE(self.used[phys / PAGE - 1]); // freed twice otherwise
        self.used[phys / PAGE - 1] = false;
        --self.in_use;
    }
    static void* reach(void* context, uint64_t phys) {
        return static_cast<Frames*>(context)->memory[phys / PAGE - 1];
    }
    HeapWindowSource source() { return {&ops, root, take_frame, give, this}; }
};

Frames g_frames;

/** The real core over the real window, with host pages standing in. */
struct Bridge {
    HeapWindow tables;
    HeapBacking backing{};
    Heap heap;

    static uint64_t virt(uint64_t host) { return host - window_base() + HEAP_WINDOW_BASE; }
    static bool map(void* context, uint64_t host) {
        auto& b = *static_cast<Bridge*>(context);
        if (!b.backing.map_page(b.backing.context, virt(host))) {
            return false;
        }
        expose(host - window_base());
        return true;
    }
    static void unmap(void* context, uint64_t host) {
        auto& b = *static_cast<Bridge*>(context);
        b.backing.unmap_page(b.backing.context, virt(host));
        hide(host - window_base());
    }
    /** A fresh window and heap, grown to `pages` pages. */
    void build(size_t pages, int which) {
        hide_all();
        g_frames.reset();
        tables = HeapWindow{};
        REQUIRE(tables.init(g_frames.source()));
        backing = tables.backing();
        heap = Heap{};
        REQUIRE(heap.init(window_base(), WINDOW, {this, map, unmap}));
        if (pages == 0) {
            return;
        }
        // One block that ends exactly at the last mapped page.
        uint8_t* big = take(heap, fill(pages * PAGE));
        REQUIRE(heap.mapped_bytes() == pages * PAGE);
        if (which == 1) { // leave a free block at the end and a hole in front
            REQUIRE(heap.free(big) == HeapError::Ok);
            uint8_t* hole = take(heap, 5000);
            take(heap, fill(pages * PAGE - 5040 - 2 * PAGE));
            REQUIRE(heap.free(hole) == HeapError::Ok);
        }
    }
};

/** Page tables a growth from `from` to `to` pages has to add under one PDPT. */
size_t new_tables(size_t from, size_t to) {
    const size_t directories = from == 0 ? 1 : 0; // the PD comes with page one
    return directories + (to + 511) / 512 - (from + 511) / 512;
}

/** Index pages for `pages` pages of blocks: a bit per 16 bytes, 4 bytes each. */
size_t index_pages(size_t pages) {
#ifdef HEAP_PARANOID
    static_cast<void>(pages);
    return 0;
#else
    return (pages + 127) / 128 + (pages + 1023) / 1024;
#endif
}

/** Frames a growth from `from` to `to` pages of blocks takes. */
size_t growth_cost(size_t from, size_t to) {
    size_t tables = new_tables(from, to);
#ifndef HEAP_PARANOID
    tables += from == 0 ? 1 : 0; // the index has a page table of its own
#endif
    return to - from + index_pages(to) - index_pages(from) + tables;
}

uint64_t sweep_frames() {
    // Empty, small, and just below, on and above the 2 MiB table boundary.
    const size_t starts[] = {0, 16, 504, 511, 512, 520};
    const size_t requests[] = {100, 5 * PAGE, 24 * PAGE};
    uint64_t cases = 0, crossings = 0;
    static Bridge bridge;
    Layout layout;
    for (const size_t start : starts) {
        for (int which = 0; which < (start == 0 ? 1 : 2); ++which) {
            for (const size_t request : requests) {
                bridge.build(start, which);
                layout.read(start * PAGE);
                const Placement want =
                    place(layout, start * PAGE, WINDOW, request, 16);
                REQUIRE(want.fits);
                if (!want.grows) {
                    continue;
                }
                const size_t step = start + want.step / PAGE;
                const size_t least = start + want.least / PAGE;
                const size_t step_cost = growth_cost(start, step);
                const size_t least_cost = growth_cost(start, least);
                // A failed first attempt gives its frames back, but the budget
                // it spent stays spent, so a retry needs both.
                for (size_t budget = 0; budget <= step_cost + 1; ++budget, ++g_at.op) {
                    bridge.build(start, which);
                    const size_t held = bridge.tables.frames_held();
                    const size_t used = g_frames.in_use;
                    const std::vector<uint8_t> saved = snapshot(start * PAGE);
                    g_frames.budget = budget;
                    HeapError error = HeapError::Ok;
                    void* got = bridge.heap.allocate(request, 16, error);
                    REQUIRE(error == HeapError::Ok);
                    const size_t mapped = bridge.heap.mapped_bytes() / PAGE;
                    if (got == nullptr) {
                        REQUIRE(budget < step_cost);
                        REQUIRE(mapped == start);
                        REQUIRE(bridge.tables.frames_held() == held);
                        REQUIRE(g_frames.in_use == used);
                        REQUIRE(saved.empty() ||
                                memcmp(saved.data(), window(), saved.size()) == 0);
                    } else {
                        REQUIRE(got == window() + want.payload);
                        REQUIRE(mapped == (budget >= step_cost ? step : least));
                        REQUIRE(budget >= least_cost);
                        const size_t added = growth_cost(start, mapped);
                        REQUIRE(bridge.tables.frames_held() == held + added);
                        REQUIRE(g_frames.in_use == used + added);
                    }
                    Translation t{};
                    REQUIRE(translate(g_frames.ops, g_frames.root,
                                      HEAP_WINDOW_BASE + mapped * PAGE,
                                      t) == PageResult::NotMapped);
                    HeapStats stats{};
                    REQUIRE(bridge.heap.check(stats) == HeapError::Ok);
                    crossings += start < 512 && step > 512;
                    ++cases;
                }
            }
        }
    }
    REQUIRE(crossings != 0); // some run needed a new table halfway
    return cases;
}

} // namespace

/* --- Public API --- */

uint64_t sweep_corruption() {
    uint64_t cases = sweep_headers(false) + sweep_headers(true) + sweep_merged();
#ifndef HEAP_PARANOID
    cases += sweep_index();
#endif
    return cases;
}

uint64_t sweep_growth() { return sweep_pages() + sweep_frames(); }

} // namespace fuzz
