/**
 * @file    tests/test_heap.cpp
 * @brief   Tests for the kernel heap and the window that backs it.
 * @usage   Part of `make test`. Unmapped heap pages are poisoned for ASan.
 *
 * Copyright (c) 2026 Muhammad Nouraei.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/heap_window.h>
#include <sanitizer/asan_interface.h>
#include <string.h>

#include "test.h"

using namespace chicken::memory;

namespace {

/* --- Internal Constants --- */

constexpr size_t PAGE = HEAP_PAGE_SIZE;
constexpr size_t PAGES = 2048; // 8 MiB window

// The block area, then whatever the heap keeps above it.
alignas(HEAP_PAGE_SIZE) uint8_t g_memory[Heap::footprint(PAGES * PAGE)];
uint8_t (&g_window)[PAGES * PAGE] =
    *reinterpret_cast<uint8_t (*)[PAGES * PAGE]>(g_memory);

/* --- A heap over host memory --- */

struct Arena {
    Heap heap;
    size_t mapped_pages = 0; /**< Of blocks. */
    size_t index_pages = 0;
    size_t calls = SIZE_MAX; /**< map_page calls that may still succeed. */
    uint64_t top = 0;        /**< End of the block area. */
    size_t page_limit = PAGES; /**< map_page fails once this many are mapped. */

    explicit Arena(size_t pages = PAGES) {
        ASAN_POISON_MEMORY_REGION(g_memory, sizeof(g_memory));
        top = base() + pages * PAGE;
        CHECK(heap.init(base(), pages * PAGE, {this, map, unmap}));
    }
    ~Arena() { ASAN_UNPOISON_MEMORY_REGION(g_memory, sizeof(g_memory)); }

    static uint64_t base() { return reinterpret_cast<uint64_t>(g_window); }
    static bool map(void* context, uint64_t virt) {
        auto& self = *static_cast<Arena*>(context);
        const bool index = virt >= self.top;
        if (self.calls == 0 || (!index && self.mapped_pages >= self.page_limit)) {
            return false;
        }
        --self.calls;
        ++(index ? self.index_pages : self.mapped_pages);
        ASAN_UNPOISON_MEMORY_REGION(reinterpret_cast<void*>(virt), PAGE);
        // Real frames arrive with old contents.
        memset(reinterpret_cast<void*>(virt), 0x5A, PAGE);
        return true;
    }
    static void unmap(void* context, uint64_t virt) {
        auto& self = *static_cast<Arena*>(context);
        --(virt >= self.top ? self.index_pages : self.mapped_pages);
        ASAN_POISON_MEMORY_REGION(reinterpret_cast<void*>(virt), PAGE);
    }

    uint8_t* alloc(size_t size, size_t alignment = 16) {
        HeapError error = HeapError::Ok;
        void* block = heap.allocate(size, alignment, error);
        CHECK(error == HeapError::Ok);
        return static_cast<uint8_t*>(block);
    }
    HeapStats stats() const {
        HeapStats out{};
        CHECK(heap.check(out) == HeapError::Ok);
        return out;
    }
    bool one_free_block() const {
        const HeapStats s = stats();
        return s.used_blocks == 0 && s.free_blocks == 1 &&
               s.free_bytes == s.mapped_bytes;
    }
};

uint8_t* at(uint64_t offset) { return g_window + offset; }
/** The request whose block is exactly `block` bytes. */
constexpr size_t fill(size_t block) { return block - HEAP_HEADER_SIZE - HEAP_TAIL_MIN; }

/* --- Tests --- */

void test_split_and_reuse() {
    Arena arena;
    CHECK(arena.alloc(0) == nullptr && arena.mapped_pages == 0);
    uint8_t* a = arena.alloc(1);
    uint8_t* b = arena.alloc(100);
    CHECK(a == at(32) && b == at(HEAP_MIN_BLOCK + 32));
    CHECK(arena.stats().mapped_bytes == HEAP_GROW_STEP);
    CHECK(arena.stats().used_blocks == 2 && arena.stats().free_blocks == 1);
    CHECK(arena.heap.free(a) == HeapError::Ok);
    CHECK(a[0] == HEAP_POISON);
    CHECK(arena.alloc(8) == a); // first fit reuses the hole
    CHECK(arena.heap.free(a) == HeapError::Ok);
    CHECK(arena.heap.free(b) == HeapError::Ok);
    CHECK(arena.one_free_block());
}

void test_coalesce_orders() {
    const int orders[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2},
                              {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    for (const auto& order : orders) {
        Arena arena;
        uint8_t* blocks[3] = {arena.alloc(64), arena.alloc(64), arena.alloc(64)};
        uint8_t* fence = arena.alloc(64);
        for (const int i : order) {
            CHECK(arena.heap.free(blocks[i]) == HeapError::Ok);
            arena.stats(); // also fails on two adjacent free blocks
        }
        CHECK(arena.stats().free_blocks == 2);
        CHECK(arena.heap.free(fence) == HeapError::Ok);
        CHECK(arena.one_free_block());
    }
}

void test_front_gaps() {
    // Where the free block starts modulo 64 decides the gap a 64-byte
    // alignment would leave: 0, 16, 32 or 48. The middle two are not blocks.
    const struct {
        size_t filler, gap;
    } cases[] = {{96, 0}, {80, 80}, {64, 96}, {48, 48}};
    for (const auto& c : cases) {
        Arena arena;
        uint8_t* filler = arena.alloc(fill(c.filler));
        uint8_t* p = arena.alloc(24, 64);
        CHECK(p == at(c.filler + c.gap + 32));
        CHECK(reinterpret_cast<uint64_t>(p) % 64 == 0);
        CHECK(arena.stats().free_blocks == (c.gap != 0 ? 2u : 1u));
        CHECK(arena.heap.free(p) == HeapError::Ok);
        CHECK(arena.heap.free(filler) == HeapError::Ok);
        CHECK(arena.one_free_block());
    }
}

void test_tail_remainders() {
    constexpr size_t HOLE = 160;
    const size_t rests[] = {0, 16, 32, 48};
    for (const size_t rest : rests) {
        Arena arena;
        uint8_t* hole = arena.alloc(fill(HOLE));
        uint8_t* fence = arena.alloc(8);
        CHECK(arena.heap.free(hole) == HeapError::Ok);
        const size_t size = fill(HOLE - rest);
        uint8_t* p = arena.alloc(size);
        CHECK(p == hole);
        const bool split = rest >= HEAP_MIN_BLOCK;
        CHECK(arena.stats().free_blocks == (split ? 2u : 1u));

        // Every byte after the request is canary, absorbed slack included.
        const size_t block = split ? HOLE - rest : HOLE;
        const size_t ends[] = {size, block - HEAP_HEADER_SIZE - 1};
        for (const size_t offset : ends) {
            const uint8_t saved = p[offset];
            p[offset] = static_cast<uint8_t>(saved ^ 0xFF);
            CHECK(arena.heap.free(p) == HeapError::Overrun);
            p[offset] = saved;
        }
        if (split) {
            CHECK(arena.alloc(8) == at(HOLE - rest + 32));
            CHECK(arena.heap.free(at(HOLE - rest + 32)) == HeapError::Ok);
        }
        CHECK(arena.heap.free(p) == HeapError::Ok);
        CHECK(arena.heap.free(fence) == HeapError::Ok);
        CHECK(arena.one_free_block());
    }
}

void test_alignments_and_sizes() {
    const size_t sizes[] = {1,    7,    8,    9,    15,   16,   17,   39,
                            40,   41,   63,   64,   65,   4040, 4055, 4056,
                            4057, 4064, 4095, 4096, 4097, 8192, 65536};
    Arena arena;
    for (size_t alignment = 16; alignment <= 4096; alignment *= 2) {
        uint8_t* live[sizeof(sizes) / sizeof(sizes[0])];
        size_t n = 0;
        for (const size_t size : sizes) {
            uint8_t* p = arena.alloc(size, alignment);
            CHECK(p != nullptr &&
                  reinterpret_cast<uint64_t>(p) % alignment == 0);
            if (p != nullptr) {
                memset(p, 0x77, size);
                live[n++] = p;
            }
        }
        arena.stats();
        while (n != 0) {
            CHECK(arena.heap.free(live[--n]) == HeapError::Ok);
        }
        CHECK(arena.one_free_block());
    }
    CHECK(arena.alloc(10, 1) != nullptr); // below 16 counts as 16
    CHECK(arena.alloc(10, 8192) != nullptr);
}

void test_impossible_requests() {
    Arena arena;
    const size_t window = PAGES * PAGE;
    const size_t sizes[] = {SIZE_MAX,   SIZE_MAX - 39, SIZE_MAX - 4096,
                            window + 1, window,        window - 39};
    for (const size_t size : sizes) {
        CHECK(arena.alloc(size) == nullptr);
    }
    const size_t alignments[] = {0, 3, 24, 4097, SIZE_MAX, size_t{1} << 63, window * 2};
    for (const size_t alignment : alignments) {
        CHECK(arena.alloc(8, alignment) == nullptr);
    }
    CHECK(arena.mapped_pages == 0);
    CHECK(arena.alloc(window - 40) != nullptr); // the whole window, exactly
    CHECK(arena.alloc(1) == nullptr);

    // An alignment as large as the window may or may not fall inside it,
    // depending on where the window is, but never yields a wrong pointer.
    Arena wide;
    uint8_t* p = wide.alloc(8, window);
    CHECK(p == nullptr || reinterpret_cast<uint64_t>(p) % window == 0);
    wide.stats();

    Heap unused;
    HeapError error = HeapError::Ok;
    CHECK(unused.allocate(8, 16, error) == nullptr && error == HeapError::Ok);
    CHECK(!unused.init(Arena::base() + 8, PAGE, {nullptr, Arena::map, Arena::unmap}));
    CHECK(!unused.init(Arena::base(), PAGE, {nullptr, nullptr, Arena::unmap}));
}

void test_bad_pointers() {
    Arena arena;
    Heap& heap = arena.heap;
    CHECK(heap.free(nullptr) == HeapError::Ok);
    CHECK(heap.free(at(32)) == HeapError::NotAllocation); // nothing mapped yet
    uint8_t* a = arena.alloc(200);
    uint8_t outside = 0;
    CHECK(heap.free(&outside) == HeapError::OutsideHeap);
    CHECK(heap.free(reinterpret_cast<void*>(Arena::base() - 16)) == HeapError::OutsideHeap);
    CHECK(heap.free(reinterpret_cast<void*>(Arena::base() + sizeof(g_window))) ==
          HeapError::OutsideHeap);
    // Above the mapped end: ASan would report any read there.
    const size_t mapped = heap.mapped_bytes();
    CHECK(heap.free(at(mapped)) == HeapError::NotAllocation);
    CHECK(heap.free(at(mapped + 32)) == HeapError::NotAllocation);
    CHECK(heap.free(at(sizeof(g_window) - 16)) == HeapError::NotAllocation);

    CHECK(heap.free(a + 16) == HeapError::NotAllocation); // interior
    CHECK(heap.free(a + 1) == HeapError::NotAllocation);  // misaligned
    CHECK(heap.free(at(0)) == HeapError::NotAllocation);  // a header
    CHECK(heap.free(at(16)) == HeapError::NotAllocation);
    CHECK(heap.free(at(4096)) == HeapError::NotAllocation); // never handed out
    CHECK(heap.free(a) == HeapError::Ok);
}

void test_double_free() {
    for (int shape = 0; shape < 4; ++shape) {
        Arena arena;
        Heap& heap = arena.heap;
        uint8_t* a = arena.alloc(64);
        uint8_t* b = arena.alloc(64);
        uint8_t* c = arena.alloc(64);
        uint8_t* fence = arena.alloc(64);
        if (shape == 1 || shape == 3) {
            CHECK(heap.free(a) == HeapError::Ok); // b will merge left
        }
        if (shape == 2 || shape == 3) {
            CHECK(heap.free(c) == HeapError::Ok); // b will merge right
        }
        CHECK(heap.free(b) == HeapError::Ok);
        CHECK(heap.free(b) == HeapError::DoubleFree);
        if (shape == 1 || shape == 3) {
            CHECK(heap.free(a) == HeapError::DoubleFree);
        }
        if (shape == 2 || shape == 3) {
            CHECK(heap.free(c) == HeapError::DoubleFree);
        }
        CHECK(heap.free(fence) == HeapError::Ok);
        arena.stats();
    }
}

void test_corruption() {
    Arena arena;
    Heap& heap = arena.heap;
    uint8_t* a = arena.alloc(24);
    uint8_t* b = arena.alloc(24);
    uint8_t* c = arena.alloc(24);
    memset(a, 0x11, 24);

    const uint8_t over = a[24];
    a[24] = static_cast<uint8_t>(over ^ 1); // one byte past the request
    HeapStats stats{};
    CHECK(heap.check(stats) == HeapError::Overrun);
    CHECK(heap.free(a) == HeapError::Overrun);
    a[24] = over;

    // Each header field of b, including the last byte before its payload.
    const size_t backs[] = {32, 24, 16, 1};
    for (const size_t back : backs) {
        uint8_t* byte = b - back;
        *byte ^= 0x10;
        CHECK(heap.check(stats) == HeapError::CorruptHeader);
        CHECK(heap.free(b) == HeapError::CorruptHeader);
        CHECK(heap.free(c) == HeapError::CorruptHeader); // met on the way
        CHECK(heap.free(a) == HeapError::CorruptHeader); // the neighbour
        HeapError error = HeapError::Ok;
        CHECK(heap.allocate(8, 16, error) == nullptr);
        CHECK(error == HeapError::CorruptHeader);
        *byte ^= 0x10;
    }
    CHECK(a[0] == 0x11); // no refused free poisoned it
    CHECK(heap.free(a) == HeapError::Ok);
    CHECK(heap.free(b) == HeapError::Ok);
    CHECK(heap.free(c) == HeapError::Ok);
    CHECK(arena.one_free_block());
}

/* --- Forged headers: a correct check over impossible fields --- */

// A copy of the core's hash; test_forged_headers() proves it still matches.
uint64_t header_hash(uint64_t address, const uint64_t (&field)[3]) {
    uint64_t value = 0x9E3779B97F4A7C15ull;
    const uint64_t words[] = {address, field[0], field[1], field[2]};
    for (const uint64_t word : words) {
        value = (value ^ word) * 0xBF58476D1CE4E5B9ull;
        value ^= value >> 31;
    }
    return value;
}

void forge(uint8_t* block, uint64_t size, uint64_t requested, uint64_t state) {
    uint64_t* header = reinterpret_cast<uint64_t*>(block);
    const uint64_t field[3] = {size, requested, state};
    memcpy(header, field, sizeof(field));
    header[3] = header_hash(reinterpret_cast<uint64_t>(block), field);
}

// A size that stops 16 or 32 bytes short of the mapped end would have the next
// walk read a header that is partly unmapped.
void test_partial_header() {
    const size_t shortfalls[] = {16, 32};
    for (const size_t short_by : shortfalls) {
        Arena arena(32); // 16 mapped, room to ask for more
        uint8_t* a = arena.alloc(fill(96));
        uint8_t* block = at(96); // the free block that reaches the mapped end
        const size_t size = arena.heap.mapped_bytes() - 96 - short_by;
        forge(block, size, 0, reinterpret_cast<uint64_t*>(block)[2]);
        HeapStats stats{};
        CHECK(arena.heap.check(stats) == HeapError::CorruptHeader);
        HeapError error = HeapError::Ok;
        CHECK(arena.heap.allocate(1 << 16, 16, error) == nullptr);
        CHECK(error == HeapError::CorruptHeader);
        CHECK(arena.heap.free(at(arena.heap.mapped_bytes() - 16)) ==
              HeapError::CorruptHeader);
        // Nor may the block in front merge with it.
        CHECK(arena.heap.free(a) == HeapError::CorruptHeader);
    }
}

void test_growth() {
    Arena arena;
    uint8_t* a = arena.alloc(fill(HEAP_GROW_STEP - 4096));
    // The free block at the end is extended, not left behind.
    uint8_t* b = arena.alloc(10000);
    CHECK(b == at(HEAP_GROW_STEP - 4096 + 32));
    CHECK(arena.heap.mapped_bytes() > HEAP_GROW_STEP);
    CHECK(arena.stats().free_blocks == 1);
    CHECK(arena.heap.free(a) == HeapError::Ok);
    CHECK(arena.heap.free(b) == HeapError::Ok);
    CHECK(arena.one_free_block());

    // The size alone fits the last block; the aligned address does not.
    Arena aligned;
    uint8_t* filler = aligned.alloc(fill(HEAP_GROW_STEP - 4000));
    uint8_t* p = aligned.alloc(3000, 4096);
    CHECK(p == at(HEAP_GROW_STEP));
    CHECK(aligned.heap.mapped_bytes() > HEAP_GROW_STEP);
    CHECK(aligned.heap.free(p) == HeapError::Ok);
    CHECK(aligned.heap.free(filler) == HeapError::Ok);
    CHECK(aligned.one_free_block());
}

void test_growth_failure() {
    // 5 pages are needed beyond the first step, which would map 16.
    constexpr size_t REQUEST = 4 * PAGE + 100;
    for (size_t extra = 0; extra <= 16; ++extra) {
        Arena arena;
        uint8_t* a = arena.alloc(fill(HEAP_GROW_STEP - 64));
        memset(a, 0x42, 64);
        const size_t before = arena.mapped_pages;
        arena.page_limit = before + extra;
        uint8_t* p = arena.alloc(REQUEST);
        arena.stats();
        if (extra < 5) {
            CHECK(p == nullptr && arena.mapped_pages == before);
            CHECK(arena.heap.mapped_bytes() == before * PAGE);
        } else {
            CHECK(p != nullptr); // at worst the exact need was retried
            CHECK(arena.mapped_pages == before + (extra < 16 ? 5 : 16));
        }
        CHECK(a[63] == 0x42);
    }
}

#ifndef HEAP_PARANOID
// Every map call of a growth fails in turn, the two kinds of index page too.
void test_index_growth_failure() {
    // Past 4 MiB a growth needs new pages of blocks, bitmap and leaves.
    constexpr size_t BEFORE = (4u << 20) - 2 * PAGE;
    constexpr size_t REQUEST = 64 * PAGE;
    Arena probe;
    CHECK(probe.alloc(BEFORE - 40) != nullptr);
    const size_t pages = probe.mapped_pages, index = probe.index_pages;
    probe.calls = SIZE_MAX;
    CHECK(probe.alloc(REQUEST) != nullptr);
    const size_t needed = SIZE_MAX - probe.calls;
    CHECK(probe.index_pages == index + 2); // one more of each
    CHECK(needed == probe.mapped_pages - pages + 2);

    for (size_t calls = 0; calls < needed; ++calls) {
        Arena arena;
        uint8_t* a = arena.alloc(BEFORE - 40);
        a[0] = 0x42;
        arena.calls = calls;
        uint8_t* p = arena.alloc(REQUEST);
        CHECK(p == nullptr);
        CHECK(arena.mapped_pages == pages && arena.index_pages == index);
        CHECK(arena.heap.mapped_bytes() == pages * PAGE);
        arena.stats(); // also compares the index with the blocks
        arena.calls = SIZE_MAX;
        CHECK(arena.alloc(REQUEST) != nullptr);
        CHECK(a[0] == 0x42);
        arena.stats();
    }
}

// The index is checked against the blocks, and a wrong answer is refused.
void test_index_damage() {
    Arena arena;
    uint8_t* a = arena.alloc(24);
    uint8_t* b = arena.alloc(24);
    CHECK(arena.alloc(24) != nullptr);
    uint64_t* bits = reinterpret_cast<uint64_t*>(arena.top + PAGE);
    HeapStats stats{};
    const uint64_t saved = bits[0];

    bits[0] |= 1ull << 1; // a start inside the first block
    CHECK(arena.heap.check(stats) == HeapError::CorruptHeader);
    CHECK(arena.heap.free(a) == HeapError::CorruptHeader);
    CHECK(arena.heap.free(a + 16) == HeapError::CorruptHeader);
    bits[0] = saved & ~(1ull << (b - g_window - 32) / 16); // b's start lost
    CHECK(arena.heap.check(stats) == HeapError::CorruptHeader);
    CHECK(arena.heap.free(b) == HeapError::CorruptHeader);
    CHECK(arena.heap.free(a) == HeapError::CorruptHeader);
    bits[0] = saved;
    CHECK(arena.heap.check(stats) == HeapError::Ok);

    // A stray start so near the mapped end that no header fits behind it.
    const size_t last = (arena.heap.mapped_bytes() - 16) / 16;
    bits[last / 64] ^= 1ull << last % 64;
    CHECK(arena.heap.free(at(arena.heap.mapped_bytes() - 16)) ==
          HeapError::CorruptHeader);
    bits[last / 64] ^= 1ull << last % 64;

    uint32_t* leaf = reinterpret_cast<uint32_t*>(
        arena.top + PAGE + HeapIndex::bitmap_bytes(PAGES * PAGE));
    const uint32_t size = leaf[0];
    HeapError error = HeapError::Ok;
    const uint32_t wrongs[] = {size + 16, size - 16};
    for (const uint32_t wrong : wrongs) {
        leaf[0] = wrong;
        CHECK(arena.heap.check(stats) == HeapError::CorruptHeader);
    }
    leaf[0] = size + 16; // promises more than the page has
    // No aligned fit in the page, so its stated largest size is compared.
    CHECK(arena.heap.allocate(size - 40, 4096, error) == nullptr);
    CHECK(error == HeapError::CorruptHeader);
    leaf[0] = size;
    CHECK(arena.heap.free(a) == HeapError::Ok);
    CHECK(arena.heap.free(b) == HeapError::Ok);
}
#endif

void test_stress() {
    constexpr size_t SLOTS = 400;
    constexpr int OPERATIONS = 150000;
    static uint8_t* live[SLOTS];
    static size_t sizes[SLOTS];
    memset(live, 0, sizeof(live));

    Arena arena;
    uint64_t state = 0x1234567890ABCDEFull; // fixed seed
    const auto next = [&state] {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return state;
    };
    size_t corrupted = 0, errors = 0, allocations = 0;
    const auto release = [&](size_t i) {
        for (size_t n = 0; n < sizes[i]; ++n) {
            corrupted += live[i][n] != static_cast<uint8_t>(i + 1);
        }
        errors += arena.heap.free(live[i]) != HeapError::Ok;
        live[i] = nullptr;
    };
    for (int op = 0; op < OPERATIONS; ++op) {
        const size_t i = next() % SLOTS;
        if (live[i] != nullptr) {
            release(i);
        } else {
            const uint64_t pick = next();
            const size_t size = 1 + (pick % 16 == 0 ? next() % 20000 : next() % 300);
            const size_t alignment = pick % 8 == 1 ? size_t{16} << (next() % 9) : 16;
            live[i] = arena.alloc(size, alignment);
            sizes[i] = size;
            if (live[i] != nullptr) {
                ++allocations;
                errors += reinterpret_cast<uint64_t>(live[i]) % alignment != 0;
                memset(live[i], static_cast<uint8_t>(i + 1), size);
            }
        }
        if (op % 500 == 0) {
            HeapStats s{};
            errors += arena.heap.check(s) != HeapError::Ok;
        }
    }
    for (size_t i = 0; i < SLOTS; ++i) {
        if (live[i] != nullptr) {
            release(i);
        }
    }
    CHECK(corrupted == 0 && errors == 0 && allocations > 50000);
    CHECK(arena.one_free_block());
}

/* --- The window over pretend page tables --- */

/** A tiny physical memory holding table and data frames. */
struct Frames {
    static constexpr size_t COUNT = 128;
    alignas(HEAP_PAGE_SIZE) uint64_t memory[COUNT][512] = {};
    bool used[COUNT] = {};
    size_t budget = SIZE_MAX; /**< Allocations that may still succeed. */
    PageTableOps ops{this, take, give, reach};
    uint64_t root = 0;

    Frames() { take(this, root); }

    static bool take(void* context, uint64_t& out) {
        auto& self = *static_cast<Frames*>(context);
        if (self.budget == 0) {
            return false;
        }
        for (size_t i = 0; i < COUNT; ++i) {
            if (!self.used[i]) {
                --self.budget;
                self.used[i] = true;
                memset(self.memory[i], 0, PAGE);
                out = (i + 1) * PAGE;
                return true;
            }
        }
        return false;
    }
    static void give(void* context, uint64_t phys) {
        static_cast<Frames*>(context)->used[phys / PAGE - 1] = false;
    }
    static void* reach(void* context, uint64_t phys) {
        return static_cast<Frames*>(context)->memory[phys / PAGE - 1];
    }
    size_t in_use() const {
        size_t n = 0;
        for (const bool u : used) {
            n += u;
        }
        return n;
    }
    HeapWindowSource source() { return {&ops, root, take, give, this}; }
    uint64_t slot() const { return memory[root / PAGE - 1][384]; }
};

/** Runs the real core and the real window: host addresses stand in. */
struct Bridge {
    HeapBacking window;
    static uint64_t virt(uint64_t host) { return host - Arena::base() + HEAP_WINDOW_BASE; }
    static bool map(void* context, uint64_t host) {
        auto& b = *static_cast<Bridge*>(context);
        return b.window.map_page(b.window.context, virt(host));
    }
    static void unmap(void* context, uint64_t host) {
        auto& b = *static_cast<Bridge*>(context);
        b.window.unmap_page(b.window.context, virt(host));
    }
};

void test_window_failed_first_growth() {
    static Frames frames;
    HeapWindow window;
    CHECK(window.init(frames.source()));
    const uint64_t entry = frames.slot();
    CHECK(entry != 0 && window.frames_held() == 1 && frames.in_use() == 2);
    HeapWindow second;
    CHECK(!second.init(frames.source())); // the slot is taken

    Bridge bridge{window.backing()};
    Heap heap;
    CHECK(heap.init(Arena::base(), PAGES * PAGE, {&bridge, Bridge::map, Bridge::unmap}));
    // Fail at each of the frames a first five-page growth needs: PD, PT, pages.
    HeapError error = HeapError::Ok;
    for (size_t budget = 0; budget < 7; ++budget) {
        frames.budget = budget;
        CHECK(heap.allocate(4 * PAGE, 16, error) == nullptr); // 5 pages, 7 frames
        CHECK(error == HeapError::Ok && heap.mapped_bytes() == 0);
        CHECK(frames.slot() == entry); // entry and PDPT stay
        CHECK(window.frames_held() == 1 && frames.in_use() == 2);
    }

    frames.budget = SIZE_MAX;
    for (size_t i = 0; i < 4; ++i) {
        CHECK(Bridge::map(&bridge, Arena::base() + i * PAGE));
    }
    CHECK(window.frames_held() == 7); // PDPT, PD, PT and four pages
    Translation t{};
    CHECK(translate(frames.ops, frames.root, HEAP_WINDOW_BASE + PAGE, t) == PageResult::Ok);
    CHECK((t.flags & PAGE_WRITABLE) != 0 && (t.flags & PAGE_NO_EXECUTE) != 0 &&
          (t.flags & PAGE_USER) == 0);
    for (size_t i = 0; i < 4; ++i) {
        Bridge::unmap(&bridge, Arena::base() + i * PAGE);
    }
    CHECK(window.frames_held() == 1 && frames.in_use() == 2 && frames.slot() == entry);
}

void test_window_placement() {
    constexpr uint64_t IMAGE = 0xFFFFFFFF80000000ull;
    constexpr uint64_t HHDM = 0xFFFF800000000000ull;
    constexpr uint64_t LOW = HEAP_WINDOW_BASE - PAGE;
    constexpr uint64_t HIGH =
        HEAP_WINDOW_BASE + Heap::footprint(HEAP_WINDOW_SIZE) + PAGE;
    CHECK(heap_window_is_clear(HHDM, 1ull << 40, IMAGE));
    CHECK(heap_window_is_clear(HHDM, LOW - HHDM, IMAGE));
    CHECK(!heap_window_is_clear(HHDM, LOW - HHDM + 1, IMAGE));
    CHECK(!heap_window_is_clear(HHDM, UINT64_MAX, IMAGE));
    CHECK(!heap_window_is_clear(HEAP_WINDOW_BASE, PAGE, IMAGE));
    CHECK(heap_window_is_clear(HIGH, 1ull << 32, IMAGE));
    CHECK(!heap_window_is_clear(HHDM, PAGE, HIGH - PAGE));
}

} // namespace

/* --- Public API --- */

void test_heap() {
    test_split_and_reuse();
    test_coalesce_orders();
    test_front_gaps();
    test_tail_remainders();
    test_alignments_and_sizes();
    test_impossible_requests();
    test_bad_pointers();
    test_double_free();
    test_corruption();
    test_partial_header();
    test_growth();
    test_growth_failure();
#ifndef HEAP_PARANOID
    test_index_growth_failure();
    test_index_damage();
#endif
    test_stress();
    test_window_failed_first_growth();
    test_window_placement();
}
