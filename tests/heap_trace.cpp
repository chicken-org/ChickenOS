/**
 * @file    tests/heap_trace.cpp
 * @brief   Prints what the heap answers to a seeded run of requests.
 * @usage   `make test` builds it with and without HEAP_PARANOID and compares:
 *          on an undamaged heap both must return the same addresses and errors.
 *
 * Copyright (c) 2026 Muhammad Nouraei.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/heap_core.h>
#include <stdio.h>

#include <vector>

using namespace chicken::memory;

namespace {

/* --- Internal Constants --- */

constexpr size_t WINDOW = 4u << 20;
constexpr int SEEDS = 16;
constexpr int OPERATIONS = 12000;
constexpr int EPISODE = 3000; /**< Operations on one heap. */

// Room for the index too, and for aligning the start to WINDOW.
uint8_t g_raw[WINDOW + Heap::footprint(WINDOW)];

/* --- Backing --- */

struct Pages {
    uint64_t top = 0;
    size_t blocks = 0;
    size_t limit = SIZE_MAX; /**< Of block pages; index pages always succeed, */
};                           /*   so that both builds run out together.       */

bool map(void* context, uint64_t virt) {
    auto& self = *static_cast<Pages*>(context);
    if (virt < self.top) {
        if (self.blocks >= self.limit) {
            return false;
        }
        ++self.blocks;
    }
    return true;
}

void unmap(void* context, uint64_t virt) {
    auto& self = *static_cast<Pages*>(context);
    self.blocks -= virt < self.top;
}

} // namespace

/* --- Public API --- */

int main() {
    const uint64_t raw = reinterpret_cast<uint64_t>(g_raw);
    const uint64_t base = (raw + WINDOW - 1) / WINDOW * WINDOW;
    uint8_t* window = g_raw + (base - raw);

    for (int seed = 1; seed <= SEEDS; ++seed) {
        uint64_t state = static_cast<uint64_t>(seed) * 0x9E3779B97F4A7C15ull | 1;
        const auto next = [&state](uint64_t limit) {
            state ^= state << 13;
            state ^= state >> 7;
            state ^= state << 17;
            return state % limit;
        };
        Heap heap;
        Pages pages;
        size_t limit = 0;
        struct Live {
            uint64_t offset;
            size_t size;
        };
        std::vector<Live> live;
        std::vector<uint64_t> freed;

        const auto release = [&](uint64_t offset) {
            return static_cast<int>(
                heap.free(reinterpret_cast<void*>(base + offset)));
        };
        for (int op = 0; op < OPERATIONS; ++op) {
            if (op % EPISODE == 0) {
                limit = size_t{64 * 1024} << next(7);
                heap = Heap{};
                pages = {base + limit, 0, SIZE_MAX};
                if (!heap.init(base, limit, {&pages, map, unmap})) {
                    return 1;
                }
                live.clear();
                freed.clear();
            }
            const uint64_t what = next(100);
            if (what < 45 && live.size() < 200) {
                const uint64_t kind = next(64);
                const size_t size = next(64) == 0 ? 0
                                    : 1 + next(kind == 0  ? 200000
                                               : kind < 6 ? 8000
                                                          : 240);
                const size_t alignment = next(8) == 0 ? size_t{1} << next(17) : 16;
                HeapError error = HeapError::Ok;
                void* p = heap.allocate(size, alignment, error);
                const long long offset =
                    p == nullptr ? -1
                                 : static_cast<long long>(
                                       reinterpret_cast<uint64_t>(p) - base);
                printf("%d %d a %zu %zu -> %lld %d %zu\n", seed, op, size,
                       alignment, offset, static_cast<int>(error),
                       heap.mapped_bytes());
                if (p != nullptr) {
                    const auto at = static_cast<uint64_t>(offset);
                    for (size_t i = 0; i < size; ++i) {
                        window[at + i] = static_cast<uint8_t>(i);
                    }
                    live.push_back({at, size});
                }
            } else if (what < 80 && !live.empty()) {
                const size_t i = next(live.size());
                printf("%d %d f %llu -> %d\n", seed, op,
                       static_cast<unsigned long long>(live[i].offset),
                       release(live[i].offset));
                freed.push_back(live[i].offset);
                live[i] = live.back();
                live.pop_back();
            } else if (what < 86 && !freed.empty()) {
                // May since have been handed out again: both must agree anyway.
                const uint64_t offset = freed[next(freed.size())];
                bool reused = false;
                for (const Live& l : live) {
                    reused = reused || l.offset == offset;
                }
                if (!reused) {
                    printf("%d %d again %llu -> %d\n", seed, op,
                           static_cast<unsigned long long>(offset), release(offset));
                }
            } else if (what < 97) {
                // Anything from just below the window to just above it.
                uint64_t offset = next(limit + 128) - 64;
                if (next(4) != 0) {
                    offset &= ~uint64_t{15};
                }
                bool real = false;
                for (const Live& l : live) {
                    real = real || l.offset == offset;
                }
                if (!real) {
                    printf("%d %d bad %lld -> %d\n", seed, op,
                           static_cast<long long>(offset), release(offset));
                }
            } else if (what < 99 && !live.empty()) {
                const Live& l = live[next(live.size())];
                window[l.offset + l.size] ^= 1;
                printf("%d %d over %llu -> %d\n", seed, op,
                       static_cast<unsigned long long>(l.offset), release(l.offset));
                window[l.offset + l.size] ^= 1;
            } else {
                pages.limit = next(2) != 0 ? SIZE_MAX : pages.blocks + next(24);
            }
            if (op % 100 == 0) {
                HeapStats s{};
                const HeapError error = heap.check(s);
                printf("%d %d check %d %zu %zu %zu\n", seed, op,
                       static_cast<int>(error), s.used_blocks, s.free_blocks,
                       s.free_bytes);
            }
        }
    }
    return 0;
}
