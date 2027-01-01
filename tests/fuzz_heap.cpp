/**
 * @file    tests/fuzz_heap.cpp
 * @brief   Turns seeded bytes into allocate, free and misuse operations and
 *          checks the whole heap against a reference model after each one.
 * @usage   `make fuzz`, or `fuzz_heap FIRST_SEED SEEDS OPERATIONS`.
 *
 * Copyright (c) 2026 Muhammad Nouraei.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <sanitizer/asan_interface.h>
#include <sanitizer/common_interface_defs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <set>

#include "fuzz_heap.h"

namespace fuzz {

Position g_at;

namespace {

void report() {
    fprintf(stderr, "heap fuzz: seed %llu, phase %s, operation %llu\n",
            static_cast<unsigned long long>(g_at.seed), g_at.phase,
            static_cast<unsigned long long>(g_at.op));
    if (g_at.seed == 0) { // the sweeps are fixed and run before any seed
        fprintf(stderr, "repeat:    make fuzz FUZZ_SEEDS=0\n");
        return;
    }
    fprintf(stderr, "repeat:    make fuzz FUZZ_SEED=%llu FUZZ_SEEDS=1 FUZZ_OPS=%llu\n",
            static_cast<unsigned long long>(g_at.seed),
            static_cast<unsigned long long>(g_at.op + 1));
}

} // namespace

void fail(const char* file, int line, const char* what) {
    fprintf(stderr, "FAIL %s:%d: %s\n", file, line, what);
    report();
    exit(1);
}

/* --- Bytes --- */

Bytes::Bytes(uint64_t seed) : m_state(seed * 0x9E3779B97F4A7C15ull | 1) {}

uint8_t Bytes::byte() {
    if (m_left == 0) {
        m_state ^= m_state << 13;
        m_state ^= m_state >> 7;
        m_state ^= m_state << 17;
        m_word = m_state;
        m_left = 8;
    }
    const auto out = static_cast<uint8_t>(m_word);
    m_word >>= 8;
    --m_left;
    return out;
}

uint64_t Bytes::below(uint64_t limit) {
    uint64_t value = 0;
    for (uint64_t covered = limit - 1; covered != 0; covered >>= 8) {
        value = value << 8 | byte();
    }
    return value % limit;
}

/* --- A heap over host memory --- */

uint8_t* window() {
    static uint8_t raw[WINDOW + MEMORY];
    const uint64_t at = reinterpret_cast<uint64_t>(raw);
    return raw + ((WINDOW - at % WINDOW) % WINDOW);
}

void expose(uint64_t offset) {
    ASAN_UNPOISON_MEMORY_REGION(window() + offset, PAGE);
    memset(window() + offset, 0x5A, PAGE); // real frames arrive with old contents
}

void hide(uint64_t offset) { ASAN_POISON_MEMORY_REGION(window() + offset, PAGE); }

void hide_all() { ASAN_POISON_MEMORY_REGION(window(), MEMORY); }

void Arena::reset(size_t limit_bytes) {
    hide_all();
    heap = Heap{};
    limit = limit_bytes;
    mapped_pages = 0;
    page_limit = SIZE_MAX;
    index.clear();
    REQUIRE(heap.init(window_base(), limit, {this, map, unmap}));
}

bool Arena::map(void* context, uint64_t virt) {
    auto& self = *static_cast<Arena*>(context);
    if (virt >= window_base() + self.limit) { // index pages do not count
        REQUIRE(self.index.insert(virt - window_base()).second);
        expose(virt - window_base());
        return true;
    }
    if (self.mapped_pages >= self.page_limit) {
        return false;
    }
    REQUIRE(virt == window_base() + self.mapped_pages * PAGE);
    ++self.mapped_pages;
    expose(virt - window_base());
    return true;
}

void Arena::unmap(void* context, uint64_t virt) {
    auto& self = *static_cast<Arena*>(context);
    if (virt >= window_base() + self.limit) {
        REQUIRE(self.index.erase(virt - window_base()) == 1);
    } else {
        --self.mapped_pages;
    }
    hide(virt - window_base());
}

/* --- Headers --- */

uint64_t header_hash(uint64_t address, uint64_t size, uint64_t requested,
                     uint64_t state) {
    uint64_t value = 0x9E3779B97F4A7C15ull;
    const uint64_t words[] = {address, size, requested, state};
    for (const uint64_t word : words) {
        value = (value ^ word) * 0xBF58476D1CE4E5B9ull;
        value ^= value >> 31;
    }
    return value;
}

void forge(uint64_t offset, uint64_t size, uint64_t requested, uint64_t state) {
    uint64_t* header = reinterpret_cast<uint64_t*>(window() + offset);
    header[0] = size;
    header[1] = requested;
    header[2] = state;
    header[3] = header_hash(window_base() + offset, size, requested, state);
}

void Layout::read(size_t mapped) {
    blocks.clear();
    bool previous_free = false;
    for (uint64_t at = 0; at < mapped;) {
        REQUIRE(mapped - at >= HEAP_MIN_BLOCK);
        const uint64_t* h = reinterpret_cast<const uint64_t*>(window() + at);
        REQUIRE(h[3] == header_hash(window_base() + at, h[0], h[1], h[2]));
        REQUIRE(h[0] >= HEAP_MIN_BLOCK && h[0] % HEAP_ALIGNMENT == 0);
        REQUIRE(h[0] <= mapped - at);
        REQUIRE(h[2] == USED || h[2] == FREE);
        REQUIRE(!(previous_free && h[2] == FREE)); // coalescing was missed
        previous_free = h[2] == FREE;
        blocks.push_back({at, h[0], h[1], h[2]});
        at += h[0];
    }
}

size_t Layout::containing(uint64_t offset) const {
    size_t low = 0, high = blocks.size();
    while (high - low > 1) {
        const size_t middle = (low + high) / 2;
        (blocks[middle].offset <= offset ? low : high) = middle;
    }
    return low;
}

Placement place(const Layout& layout, size_t mapped, size_t limit, size_t size,
                size_t alignment) {
    if (alignment < HEAP_ALIGNMENT) {
        alignment = HEAP_ALIGNMENT;
    }
    const uint64_t need = (HEAP_HEADER_SIZE + size + HEAP_TAIL_MIN + 15) / 16 * 16;
    // The first aligned payload whose front gap is nothing or a whole block.
    const auto payload_from = [&](uint64_t block) {
        const uint64_t base = window_base();
        uint64_t p = (base + block + 32 + alignment - 1) / alignment * alignment - base;
        while (p - 32 != block && p - 32 - block < HEAP_MIN_BLOCK) {
            p += alignment;
        }
        return p;
    };
    Placement out;
    for (const Block& b : layout.blocks) {
        const uint64_t p = payload_from(b.offset);
        if (b.state == FREE && p - 32 + need <= b.offset + b.size) {
            out.fits = true;
            out.payload = p;
            return out;
        }
    }
    out.grows = true;
    const bool tail_free = !layout.blocks.empty() && layout.blocks.back().state == FREE;
    const uint64_t start = tail_free ? layout.blocks.back().offset : mapped;
    out.payload = payload_from(start);
    const uint64_t end = out.payload - 32 + need;
    out.fits = end <= limit;
    if (out.fits) {
        out.least = (end - mapped + PAGE - 1) / PAGE * PAGE;
        out.step = out.least > HEAP_GROW_STEP ? out.least : HEAP_GROW_STEP;
        if (out.step > limit - mapped) {
            out.step = limit - mapped;
        }
    }
    return out;
}

namespace {

/* --- The random run --- */

/** What the model knows about one live allocation. */
struct Live {
    size_t size;
    uint64_t pattern;
};

struct Counts {
    uint64_t allocations = 0, refused = 0, frees = 0, bad_pointers = 0,
             double_frees = 0, overruns = 0, corruptions = 0, index_damage = 0;
};

class Run {
public:
    Run(uint64_t seed, Counts& counts) : m_bytes(seed), m_counts(counts) {}

    void step() {
        const uint8_t what = m_bytes.byte();
        if (what < 104) {
            allocate();
        } else if (what < 192) {
            release();
        } else if (what < 212) {
            bad_pointer();
        } else if (what < 228) {
            free_again();
        } else if (what < 238) {
            overrun();
        } else if (what < 244) {
            corrupt();
        } else if (what < 246) {
#ifdef HEAP_PARANOID
            corrupt();
#else
            corrupt_index();
#endif
        } else if (what < 248) {
            impossible();
        } else {
            // Starve or feed the backing for the operations that follow.
            m_arena.page_limit = m_bytes.below(2) != 0
                                     ? SIZE_MAX
                                     : m_arena.mapped_pages + m_bytes.below(24);
        }
        verify();
    }

    /** Small windows are reached, large ones leave room to grow. */
    void restart() {
        m_arena.reset(size_t{64 * 1024} << m_bytes.below(7));
        m_live.clear();
        m_stale.clear();
        m_layout.blocks.clear();
    }

private:
    size_t mapped() const { return m_arena.mapped_pages * PAGE; }

    static uint64_t word(uint64_t pattern, size_t i) {
        return (pattern + i / 8) * 0x9E3779B97F4A7C15ull;
    }
    static uint8_t expected(uint64_t pattern, size_t i) {
        return static_cast<uint8_t>(word(pattern, i) >> (i % 8 * 8));
    }

    /** The whole heap, then the model against it. */
    void verify() {
        HeapStats stats{};
        REQUIRE(m_arena.heap.check(stats) == HeapError::Ok);
        REQUIRE(stats.mapped_bytes == mapped());
        REQUIRE(m_arena.heap.mapped_bytes() == mapped());
        m_layout.read(mapped());
        auto live = m_live.begin();
        size_t free_blocks = 0, free_bytes = 0;
        for (const Block& b : m_layout.blocks) {
            if (b.state == FREE) {
                ++free_blocks;
                free_bytes += b.size;
                continue;
            }
            // Same blocks in the same order, so none are lost, extra or shared.
            REQUIRE(live != m_live.end() && live->first == b.offset + 32);
            REQUIRE(b.requested == live->second.size);
            REQUIRE(b.size >= 32 + b.requested + HEAP_TAIL_MIN);
            intact(live->first, live->second);
            ++live;
        }
        REQUIRE(live == m_live.end());
        REQUIRE(stats.used_blocks == m_live.size());
        REQUIRE(stats.free_blocks == free_blocks && stats.free_bytes == free_bytes);
    }

    void intact(uint64_t offset, const Live& live) {
        const uint8_t* p = window() + offset;
        size_t i = 0;
        for (; i + 8 <= live.size; i += 8) {
            uint64_t got = 0;
            __builtin_memcpy(&got, p + i, 8);
            REQUIRE(got == word(live.pattern, i));
        }
        for (; i < live.size; ++i) {
            REQUIRE(p[i] == expected(live.pattern, i));
        }
    }

    /** Every mapped byte: the blocks, then the index. */
    std::vector<uint8_t> snapshot() const {
        std::vector<uint8_t> out(window(), window() + mapped());
        for (const uint64_t at : m_arena.index) {
            out.insert(out.end(), window() + at, window() + at + PAGE);
        }
        return out;
    }
    bool unchanged(const std::vector<uint8_t>& before) const {
        return snapshot() == before;
    }

    void allocate() {
        if (m_live.size() >= 48) {
            release();
            return;
        }
        const uint64_t kind = m_bytes.below(64);
        const size_t size = 1 + (kind == 0   ? m_bytes.below(100000)
                                 : kind < 5  ? m_bytes.below(8000)
                                             : m_bytes.below(200));
        size_t alignment = 16;
        const uint64_t odd = m_bytes.below(16);
        if (odd == 0) {
            alignment = size_t{1} << m_bytes.below(19); // 1 B to 256 KiB
        } else if (odd < 4) {
            alignment = size_t{16} << m_bytes.below(5);
        }

        const Placement want =
            place(m_layout, mapped(), m_arena.limit, size,
                  alignment > m_arena.limit ? 16 : alignment);
        const bool possible = alignment <= m_arena.limit && size <= m_arena.limit;
        const size_t before_pages = m_arena.mapped_pages;
        // Snapshots are only needed when the request has to fail.
        const bool starved =
            want.grows && want.fits &&
            before_pages + want.least / PAGE > m_arena.page_limit;
        const bool must_fail = !possible || !want.fits || starved;
        std::vector<uint8_t> before;
        if (must_fail) {
            before = snapshot();
        }

        HeapError error = HeapError::Ok;
        void* got = m_arena.heap.allocate(size, alignment, error);
        REQUIRE(error == HeapError::Ok);
        if (must_fail) {
            REQUIRE(got == nullptr && unchanged(before));
            ++m_counts.refused;
            return;
        }
        REQUIRE(got == window() + want.payload);
        REQUIRE(reinterpret_cast<uint64_t>(got) % alignment == 0);
        if (want.grows) {
            const bool whole = before_pages + want.step / PAGE <= m_arena.page_limit;
            REQUIRE(mapped() == before_pages * PAGE + (whole ? want.step : want.least));
        } else {
            REQUIRE(m_arena.mapped_pages == before_pages);
        }

        const Live live{size, ++m_pattern * 1000003};
        for (size_t i = 0; i < size; ++i) {
            window()[want.payload + i] = expected(live.pattern, i);
        }
        m_live.emplace(want.payload, live);
        forget_reused(want.payload);
        ++m_counts.allocations;
    }

    /** A stale pointer is no longer a sure double free once its bytes are reused. */
    void forget_reused(uint64_t payload) {
        const uint64_t* h =
            reinterpret_cast<const uint64_t*>(window() + payload - 32);
        // The block, plus the header a split may have written right after it.
        const uint64_t low = payload - 32, high = low + h[0] + 32;
        for (auto it = m_stale.begin(); it != m_stale.end();) {
            const uint64_t header = *it - 32;
            it = header < high && *it >= low ? m_stale.erase(it) : ++it;
        }
    }

    std::map<uint64_t, Live>::iterator any_live() {
        auto it = m_live.begin();
        for (uint64_t n = m_bytes.below(m_live.size()); n != 0; --n) {
            ++it;
        }
        return it;
    }

    void release() {
        if (m_live.empty()) {
            return;
        }
        const auto it = any_live();
        const uint64_t offset = it->first;
        const size_t size = it->second.size;
        REQUIRE(m_arena.heap.free(window() + offset) == HeapError::Ok);
        for (size_t i = 0; i < size; ++i) {
            REQUIRE(window()[offset + i] == HEAP_POISON);
        }
        m_live.erase(it);
        m_stale.insert(offset);
        ++m_counts.frees;
    }

    /** free() of something that must be refused without changing a byte. */
    void refuse(uint64_t address, HeapError want) {
        const std::vector<uint8_t> before = snapshot();
        REQUIRE(m_arena.heap.free(reinterpret_cast<void*>(address)) == want);
        REQUIRE(unchanged(before));
    }

    void bad_pointer() {
        const uint64_t base = window_base();
        const uint64_t limit = m_arena.limit;
        const uint64_t end = mapped();
        switch (m_bytes.below(6)) {
        case 0:
            REQUIRE(m_arena.heap.free(nullptr) == HeapError::Ok);
            return;
        case 1:
            refuse(m_bytes.below(2) != 0 ? base - 1 - m_bytes.below(1 << 20)
                                         : base + limit + m_bytes.below(1 << 20),
                   HeapError::OutsideHeap);
            break;
        case 2: // unmapped, so ASan fails the run if it is read
            if (end == limit) {
                return;
            }
            refuse(base + end + m_bytes.below(limit - end), HeapError::NotAllocation);
            break;
        case 3:
            if (end == 0) {
                return;
            }
            refuse(base + (m_bytes.below(end) | 1), HeapError::NotAllocation);
            break;
        case 4:
            refuse(base + m_bytes.below(2) * 16, HeapError::NotAllocation);
            break;
        default: { // any aligned address in the mapped part
            if (end == 0) {
                return;
            }
            const uint64_t at = m_bytes.below(end / 16) * 16;
            if (m_live.count(at) != 0) {
                return; // a real allocation: release() covers those
            }
            const Block& b = m_layout.blocks[m_layout.containing(at)];
            HeapError want = HeapError::NotAllocation;
            if (at >= 32 && b.state == FREE) {
                if (at == b.offset + 32) {
                    want = HeapError::DoubleFree;
                } else if (at >= b.offset + 32 && at - 32 > b.offset) {
                    const uint64_t* h =
                        reinterpret_cast<const uint64_t*>(window() + at - 32);
                    if (h[2] == MERGED &&
                        h[3] == header_hash(base + at - 32, h[0], h[1], h[2])) {
                        want = HeapError::DoubleFree;
                    }
                }
            }
            refuse(base + at, want);
            break;
        }
        }
        ++m_counts.bad_pointers;
    }

    /** Nothing has reused these, so the answer is not open to interpretation. */
    void free_again() {
        if (m_stale.empty()) {
            return;
        }
        auto it = m_stale.begin();
        for (uint64_t n = m_bytes.below(m_stale.size()); n != 0; --n) {
            ++it;
        }
        refuse(window_base() + *it, HeapError::DoubleFree);
        ++m_counts.double_frees;
    }

    void overrun() {
        if (m_live.empty()) {
            return;
        }
        const auto it = any_live();
        const Block& b = m_layout.blocks[m_layout.containing(it->first)];
        const uint64_t first = it->first + it->second.size;
        const uint64_t tail = b.offset + b.size - first;
        // Half the time the very first byte past the request.
        const uint64_t at = first + (m_bytes.below(2) != 0 ? 0 : m_bytes.below(tail));
        const auto flip = static_cast<uint8_t>(1 + m_bytes.below(255));
        window()[at] ^= flip;
        HeapStats stats{};
        REQUIRE(m_arena.heap.check(stats) == HeapError::Overrun);
        refuse(window_base() + it->first, HeapError::Overrun);
        window()[at] ^= flip;
        ++m_counts.overruns;
    }

    /** Damage one header, ask everything that walks past it, put it back. */
    void corrupt() {
        if (m_layout.blocks.empty()) {
            return;
        }
        const size_t victim = m_bytes.below(m_layout.blocks.size());
        const Block b = m_layout.blocks[victim];
        uint64_t saved[4];
        __builtin_memcpy(saved, window() + b.offset, 32);
        if (m_bytes.below(2) != 0) {
            const uint64_t bit = m_bytes.below(256);
            window()[b.offset + bit / 8] ^= static_cast<uint8_t>(1 << bit % 8);
        } else {
            const uint64_t left = mapped() - b.offset;
            // The last two stop short of the end by less than a block.
            const uint64_t sizes[] = {0,          16,        32,
                                      b.size + 8, left + 16, ~uint64_t{0} - 15,
                                      left - 16,  left - 32};
            // A used block with room for them would fail its canary first.
            const uint64_t count =
                b.state == FREE && left >= 32 + HEAP_MIN_BLOCK ? 8 : 6;
            uint64_t size = sizes[m_bytes.below(count)];
#ifndef HEAP_PARANOID
            // A plausible size that is merely wrong: only the index knows.
            if (b.state == FREE && b.size > HEAP_MIN_BLOCK && m_bytes.below(4) == 0) {
                size = b.size - 16;
            }
#endif
            forge(b.offset, size, b.requested, b.state);
        }
        HeapStats stats{};
        REQUIRE(m_arena.heap.check(stats) == HeapError::CorruptHeader);
        refuse(window_base() + b.offset + 32, HeapError::CorruptHeader);
        // The block before validates its neighbour before touching anything.
        if (victim != 0 && m_layout.blocks[victim - 1].state == USED) {
            refuse(window_base() + m_layout.blocks[victim - 1].offset + 32,
                   HeapError::CorruptHeader);
        }
#ifdef HEAP_PARANOID
        // Too big for any block here, so the walk has to reach the damage.
        const bool reached = mapped() < m_arena.limit;
#else
        // The block behind looks back before merging. Only a request that
        // grows from the last block is sure to read that one.
        if (victim + 1 < m_layout.blocks.size() &&
            m_layout.blocks[victim + 1].state == USED) {
            refuse(window_base() + m_layout.blocks[victim + 1].offset + 32,
                   HeapError::CorruptHeader);
        }
        const bool reached =
            mapped() < m_arena.limit && victim + 1 == m_layout.blocks.size();
#endif
        if (reached) {
            const std::vector<uint8_t> before = snapshot();
            HeapError error = HeapError::Ok;
            REQUIRE(m_arena.heap.allocate(mapped(), 16, error) == nullptr);
            REQUIRE(error == HeapError::CorruptHeader && unchanged(before));
        }
        __builtin_memcpy(window() + b.offset, saved, 32);
        ++m_counts.corruptions;
    }

#ifndef HEAP_PARANOID
    /** Damage the index instead of a header, then put it back. */
    void corrupt_index() {
        if (m_layout.blocks.empty()) {
            return;
        }
        const size_t victim = m_bytes.below(m_layout.blocks.size());
        const Block b = m_layout.blocks[victim];
        uint8_t* index = window() + m_arena.limit + PAGE;
        const uint64_t kind = m_bytes.below(3);
        const bool lose = kind == 0; // the start of a block goes missing
        uint64_t granule = b.offset / 16;
        if (kind == 1) { // a start appears inside a block
            granule += 1 + m_bytes.below(b.size / 16 - 1);
        }
        uint32_t* leaf =
            reinterpret_cast<uint32_t*>(index + HeapIndex::bitmap_bytes(m_arena.limit)) +
            b.offset / PAGE;
        const uint32_t saved = *leaf;
        if (kind == 2) {
            *leaf ^= uint32_t{1} << m_bytes.below(32);
        } else {
            index[granule / 8] ^= static_cast<uint8_t>(1 << granule % 8);
        }
        HeapStats stats{};
        REQUIRE(m_arena.heap.check(stats) == HeapError::CorruptHeader);
        if (lose) {
            refuse(window_base() + b.offset + 32, HeapError::CorruptHeader);
        }
        if (kind == 1 && granule >= 2) {
            // Just past the stray start, so the search backwards meets it.
            const uint64_t past = granule * 16 + 32;
            refuse(window_base() + (past < mapped() ? past : granule * 16),
                   HeapError::CorruptHeader);
        }
        if (kind != 2 && b.state == USED) {
            refuse(window_base() + b.offset + 32, HeapError::CorruptHeader);
        }
        if (kind == 2) {
            *leaf = saved;
        } else {
            index[granule / 8] ^= static_cast<uint8_t>(1 << granule % 8);
        }
        ++m_counts.index_damage;
    }
#endif

    void impossible() {
        const size_t limit = m_arena.limit;
        const size_t cases[][2] = {{0, 16},          {8, 0},
                                   {8, 48},          {limit + 1, 16},
                                   {SIZE_MAX, 16},   {SIZE_MAX - 40, 16},
                                   {8, limit * 2},   {8, size_t{1} << 63},
                                   {limit - 39, 16}, {limit, limit}};
        const auto& c = cases[m_bytes.below(10)];
        const std::vector<uint8_t> before = snapshot();
        HeapError error = HeapError::Ok;
        REQUIRE(m_arena.heap.allocate(c[0], c[1], error) == nullptr);
        REQUIRE(error == HeapError::Ok && unchanged(before));
        ++m_counts.refused;
    }

    Bytes m_bytes;
    Counts& m_counts;
    Arena m_arena;
    Layout m_layout;
    std::map<uint64_t, Live> m_live;      /**< By payload offset. */
    std::set<uint64_t> m_stale;           /**< Freed and not yet reused. */
    uint64_t m_pattern = 0;
};

} // namespace

} // namespace fuzz

/* --- Public API --- */

int main(int argc, char** argv) {
    using namespace fuzz;
    if (argc != 4) {
        fprintf(stderr, "usage: %s FIRST_SEED SEEDS OPERATIONS\n", argv[0]);
        return 2;
    }
    const uint64_t first = strtoull(argv[1], nullptr, 0);
    const uint64_t seeds = strtoull(argv[2], nullptr, 0);
    const uint64_t operations = strtoull(argv[3], nullptr, 0);
    if (first == 0) {
        fprintf(stderr, "seed 0 is taken by the sweeps; start at 1\n");
        return 2;
    }
    __sanitizer_set_death_callback(report); // sanitizer reports say where too

    g_at.phase = "corruption sweep";
    const uint64_t damaged = sweep_corruption();
    g_at.phase = "growth sweep";
    const uint64_t starved = sweep_growth();
    printf("sweeps: %llu corruption cases, %llu growth cases\n",
           static_cast<unsigned long long>(damaged),
           static_cast<unsigned long long>(starved));

    constexpr uint64_t EPISODE = 5000; // operations on one heap
    Counts counts;
    for (uint64_t seed = first; seed < first + seeds; ++seed) {
        g_at = {seed, "random", 0};
        Run run(seed, counts);
        for (; g_at.op < operations; ++g_at.op) {
            if (g_at.op % EPISODE == 0) {
                run.restart();
            }
            run.step();
        }
        printf("seed %llu: %llu operations ok\n",
               static_cast<unsigned long long>(seed),
               static_cast<unsigned long long>(operations));
        fflush(stdout);
    }
#ifdef HEAP_PARANOID
    printf("heap mode: paranoid\n");
#else
    printf("heap mode: indexed\n");
#endif
    const auto n = [](uint64_t v) { return static_cast<unsigned long long>(v); };
    printf("%llu operations: %llu allocated, %llu refused, %llu freed, "
           "%llu bad pointers, %llu double frees, %llu overruns, "
           "%llu corrupted headers, %llu damaged indexes, 0 failures\n",
           n(seeds * operations), n(counts.allocations), n(counts.refused),
           n(counts.frees), n(counts.bad_pointers), n(counts.double_frees),
           n(counts.overruns), n(counts.corruptions), n(counts.index_damage));
    return 0;
}
