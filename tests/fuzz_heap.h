/**
 * @file    tests/fuzz_heap.h
 * @brief   Shared parts of the heap fuzzer: failure reports, a heap over host
 *          memory and an independent reading of its block layout.
 * @usage   Included by the tests/fuzz_heap*.cpp files built by `make fuzz`.
 *
 * Copyright (c) 2026 Muhammad Nouraei.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_TESTS_FUZZ_HEAP_H
#define CHICKEN_TESTS_FUZZ_HEAP_H

#include <chicken/memory/heap_window.h>
#include <stddef.h>
#include <stdint.h>

#include <set>
#include <vector>

namespace fuzz {

using namespace chicken::memory;

/* --- Internal Constants --- */

constexpr size_t PAGE = HEAP_PAGE_SIZE;
constexpr size_t WINDOW = 4u << 20; /**< Also the alignment of its start. */
/** The block area and what the heap keeps above it. */
constexpr size_t MEMORY = Heap::footprint(WINDOW);

/* The core keeps these to itself. Layout::read() fails if a copy goes stale. */
constexpr uint64_t USED = 0x55534544424C4B31ull;
constexpr uint64_t FREE = 0x46524545424C4B32ull;
constexpr uint64_t MERGED = 0x4D524744424C4B33ull;

/* --- Failure reports --- */

/** @brief Where a run is, printed with any failure so it can be repeated. */
struct Position {
    uint64_t seed = 0;
    const char* phase = "setup";
    uint64_t op = 0;
};
extern Position g_at;

/** @brief Print the position and stop. */
[[noreturn]] void fail(const char* file, int line, const char* what);

#define REQUIRE(expr)                              \
    do {                                           \
        if (!(expr)) {                             \
            fuzz::fail(__FILE__, __LINE__, #expr); \
        }                                          \
    } while (0)

/* --- Bytes --- */

/** @brief The seeded byte stream that operations are decoded from. */
class Bytes {
public:
    explicit Bytes(uint64_t seed);
    uint8_t byte();
    /** @brief @return A value in [0, limit). limit must not be 0. */
    uint64_t below(uint64_t limit);

private:
    uint64_t m_state;
    uint64_t m_word = 0;
    unsigned m_left = 0;
};

/* --- A heap over host memory --- */

/** @brief The window's start. Aligned to WINDOW so that runs repeat exactly. */
uint8_t* window();
inline uint64_t window_base() { return reinterpret_cast<uint64_t>(window()); }

/** @brief Make one page of the window readable, or not, for ASan. */
void expose(uint64_t offset);
void hide(uint64_t offset);
void hide_all();

/** @brief Backing whose map_page fails once page_limit pages are mapped. */
struct Arena {
    Heap heap;
    size_t limit = 0;
    size_t mapped_pages = 0; /**< Of blocks. */
    size_t page_limit = SIZE_MAX;
    std::set<uint64_t> index; /**< Offsets of mapped index pages. */

    void reset(size_t limit_bytes);
    static bool map(void* context, uint64_t virt);
    static void unmap(void* context, uint64_t virt);
};

/* --- Headers --- */

/** @brief A copy of the core's header hash. */
uint64_t header_hash(uint64_t address, uint64_t size, uint64_t requested,
                     uint64_t state);
/** @brief Write a header whose check is right whatever the fields say. */
void forge(uint64_t offset, uint64_t size, uint64_t requested, uint64_t state);

struct Block {
    uint64_t offset, size, requested, state;
};

/** @brief The block list, read without any help from the core. */
struct Layout {
    std::vector<Block> blocks;

    /** @brief REQUIREs that the headers tile [0, mapped) exactly. */
    void read(size_t mapped);
    size_t containing(uint64_t offset) const;
};

/* --- Predictions --- */

/** @brief Where first fit has to put a request, and what growing must map. */
struct Placement {
    bool grows = false;
    bool fits = false;     /**< False if the window is too small. */
    uint64_t payload = 0;  /**< Offset of the pointer that must come back. */
    size_t least = 0;      /**< Bytes a growth cannot do without. */
    size_t step = 0;       /**< Bytes it asks for first. */
};
Placement place(const Layout& layout, size_t mapped, size_t limit, size_t size,
                size_t alignment);

/* --- Fixed sweeps (fuzz_heap_sweeps.cpp) --- */

/** @brief Every header bit and every kind of forged field. @return Cases run. */
uint64_t sweep_corruption();
/** @brief Fail growth at every page and frame. @return Cases run. */
uint64_t sweep_growth();

} // namespace fuzz

#endif /* CHICKEN_TESTS_FUZZ_HEAP_H */
