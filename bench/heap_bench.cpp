/**
 * @file    bench/heap_bench.cpp
 * @brief   Times the heap core and measures how much it walks and maps.
 * @usage   `make bench`. Host only, -O2, no sanitizers, fixed seeds.
 *
 * Copyright (c) 2026 Muhammad Nouraei.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/heap_core.h>
#include <stdio.h>
#include <stdlib.h>

#include <algorithm>
#include <chrono>
#include <vector>

using namespace chicken::memory;

/** Headers validated so far; the core counts them when built for this. */
uint64_t g_heap_headers_read = 0;

namespace {

/* --- Internal Constants --- */

constexpr size_t WINDOW = 256u << 20;
constexpr int REPEATS = 5; /**< Times are the median of this many runs. */

alignas(HEAP_PAGE_SIZE) uint8_t g_window[Heap::footprint(WINDOW)];

/** Every page the heap holds, its own bookkeeping included. */
size_t g_pages = 0;

// The pages are ordinary host memory: mapping itself is not what is measured.
bool map(void*, uint64_t) {
    ++g_pages;
    return true;
}
void unmap(void*, uint64_t) { --g_pages; }

/** What one run of a workload cost. */
struct Result {
    uint64_t allocations = 0, frees = 0;
    uint64_t allocate_ns = 0, free_ns = 0;
    uint64_t allocate_headers = 0, free_headers = 0;
    size_t requested = 0, peak_requested = 0, peak_mapped = 0;
};

uint64_t now() {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

/** A fresh heap, a seeded generator and the books for one workload. */
struct Bench {
    struct Object {
        void* pointer;
        size_t size;
    };

    Heap heap;
    Result result;
    uint64_t state;

    explicit Bench(uint64_t seed) : state(seed) {
        g_pages = 0;
        if (!heap.init(reinterpret_cast<uint64_t>(g_window), WINDOW,
                       {nullptr, map, unmap})) {
            abort();
        }
    }
    uint64_t next(uint64_t limit) {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return state % limit;
    }
    Object allocate(size_t size, size_t alignment = 16) {
        HeapError error = HeapError::Ok;
        const uint64_t headers = g_heap_headers_read;
        const uint64_t start = now();
        void* pointer = heap.allocate(size, alignment, error);
        result.allocate_ns += now() - start;
        result.allocate_headers += g_heap_headers_read - headers;
        if (pointer == nullptr) {
            abort();
        }
        ++result.allocations;
        result.requested += size;
        result.peak_requested = std::max(result.peak_requested, result.requested);
        result.peak_mapped = std::max(result.peak_mapped, g_pages * HEAP_PAGE_SIZE);
        return {pointer, size};
    }
    void release(const Object& object) {
        const uint64_t headers = g_heap_headers_read;
        const uint64_t start = now();
        const HeapError error = heap.free(object.pointer);
        result.free_ns += now() - start;
        result.free_headers += g_heap_headers_read - headers;
        if (error != HeapError::Ok) {
            abort();
        }
        ++result.frees;
        result.requested -= object.size;
    }
    /** Take one object out of the list at random. */
    Object take(std::vector<Object>& objects) {
        const size_t i = next(objects.size());
        const Object out = objects[i];
        objects[i] = objects.back();
        objects.pop_back();
        return out;
    }
    void finish() {
        HeapStats stats{};
        if (heap.check(stats) != HeapError::Ok) {
            abort();
        }
    }
};

/* --- Workloads --- */

/** Steady state: a fixed population, one free and one allocation at a time. */
template <typename Size>
void churn(Bench& b, size_t live, size_t rounds, Size size, bool aligned = false) {
    std::vector<Bench::Object> objects;
    const auto make = [&] {
        const size_t alignment = aligned ? size_t{32} << b.next(8) : 16;
        objects.push_back(b.allocate(size(), alignment));
    };
    while (objects.size() < live) {
        make();
    }
    for (size_t i = 0; i < rounds; ++i) {
        b.release(b.take(objects));
        make();
    }
}

void small_objects(Bench& b) {
    churn(b, 4000, 20000, [&] { return 16 + b.next(113); });
}

// Every power-of-two range from 16 B to 16 KiB is equally likely.
void mixed_sizes(Bench& b) {
    churn(b, 1000, 20000, [&] {
        const size_t low = size_t{16} << b.next(10);
        return low + b.next(low);
    });
}

void aligned_blocks(Bench& b) {
    churn(b, 1000, 20000, [&] { return 16 + b.next(497); }, true);
}

/** Fill, then empty in random order. */
void random_free_order(Bench& b) {
    std::vector<Bench::Object> objects;
    for (int round = 0; round < 4; ++round) {
        for (int i = 0; i < 4000; ++i) {
            objects.push_back(b.allocate(16 + b.next(241)));
        }
        while (!objects.empty()) {
            b.release(b.take(objects));
        }
    }
}

/** Thousands of small holes in front of requests that fit none of them. */
void fragmented(Bench& b) {
    std::vector<Bench::Object> all, objects;
    for (int i = 0; i < 8000; ++i) {
        all.push_back(b.allocate(32));
    }
    for (size_t i = 0; i < all.size(); i += 2) {
        b.release(all[i]);
    }
    b.result = {0, 0, 0, 0, 0, 0, b.result.requested, b.result.peak_requested,
                b.result.peak_mapped}; // measure only what follows
    for (int i = 0; i < 200; ++i) {
        objects.push_back(b.allocate(256 + b.next(256)));
    }
    for (int i = 0; i < 10000; ++i) {
        b.release(b.take(objects));
        objects.push_back(b.allocate(256 + b.next(256)));
    }
}

struct Workload {
    const char* name;
    void (*run)(Bench&);
};

double per(uint64_t total, uint64_t count) {
    return count == 0 ? 0.0 : static_cast<double>(total) / static_cast<double>(count);
}

} // namespace

/* --- Public API --- */

int main() {
    const Workload workloads[] = {{"small objects", small_objects},
                                  {"mixed sizes", mixed_sizes},
                                  {"random free order", random_free_order},
                                  {"aligned blocks", aligned_blocks},
                                  {"fragmented", fragmented}};
    printf("%-18s %10s %10s %11s %11s %10s %10s %7s\n", "workload", "alloc ns",
           "free ns", "read/alloc", "read/free", "requested", "mapped", "ratio");
    uint64_t seed = 0x1234567890ABCDEFull;
    for (const Workload& w : workloads) {
        Result r;
        uint64_t allocate_ns[REPEATS], free_ns[REPEATS];
        for (int i = 0; i < REPEATS; ++i) {
            Bench b(seed);
            w.run(b);
            b.finish();
            r = b.result; // identical every time, apart from the clock
            allocate_ns[i] = r.allocate_ns;
            free_ns[i] = r.free_ns;
        }
        std::sort(allocate_ns, allocate_ns + REPEATS);
        std::sort(free_ns, free_ns + REPEATS);
        printf("%-18s %10.0f %10.0f %11.1f %11.1f %7zu Ki %7zu Ki %7.2f\n", w.name,
               per(allocate_ns[REPEATS / 2], r.allocations),
               per(free_ns[REPEATS / 2], r.frees),
               per(r.allocate_headers, r.allocations),
               per(r.free_headers, r.frees), r.peak_requested / 1024,
               r.peak_mapped / 1024, per(r.peak_mapped, r.peak_requested));
        ++seed;
    }
    return 0;
}
