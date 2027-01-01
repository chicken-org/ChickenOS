/**
 * @file    include/chicken/memory/heap_core.h
 * @brief   First-fit heap allocator over a window that grows page by page.
 * @usage   Pure logic; heap.cpp gives it real pages and turns errors into panics.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 *
 * Blocks sit back to back, each a multiple of 16 bytes:
 *
 *   [ size | requested | state | check ][ payload ][ tail canary ... ]
 *
 * Every walk validates a header before using it. Not locked.
 */
#ifndef CHICKEN_MEMORY_HEAP_CORE_H
#define CHICKEN_MEMORY_HEAP_CORE_H

#include <stddef.h>
#include <stdint.h>

namespace chicken::memory {

/* --- Internal Constants --- */

/** @brief Least alignment of every pointer, and the unit of block sizes. */
constexpr size_t HEAP_ALIGNMENT = 16;
/** @brief Bytes before each payload. */
constexpr size_t HEAP_HEADER_SIZE = 32;
/** @brief Least canary bytes after the requested size. */
constexpr size_t HEAP_TAIL_MIN = 8;
/** @brief Smallest block: header, one payload byte and the canary, rounded up. */
constexpr size_t HEAP_MIN_BLOCK = 48;
/** @brief Unit of backing memory. */
constexpr size_t HEAP_PAGE_SIZE = 4096;
/** @brief Preferred growth step. */
constexpr size_t HEAP_GROW_STEP = 64 * 1024;
/** @brief What free memory is filled with. */
constexpr uint8_t HEAP_POISON = 0xDD;

/* --- Public API --- */

/** @brief Why an operation was refused. */
enum class HeapError {
    Ok,
    OutsideHeap,   /**< Pointer is not in the window. */
    NotAllocation, /**< In the window, but not a payload the heap handed out. */
    DoubleFree,    /**< The block is already free. */
    CorruptHeader, /**< A header failed validation. */
    Overrun        /**< The tail canary was overwritten. */
};

/** @brief How the heap gets and returns its pages. */
struct HeapBacking {
    void* context; /**< Passed to every callback. */
    /** Make one page at virt readable and writable. Nothing changes on failure. */
    bool (*map_page)(void* context, uint64_t virt);
    /** Undo map_page(). */
    void (*unmap_page)(void* context, uint64_t virt);
};

/** @brief What a consistency check counted. */
struct HeapStats {
    size_t mapped_bytes;
    size_t used_blocks;
    size_t free_blocks;
    size_t free_bytes; /**< Including headers of free blocks. */
};

/** @brief The allocator. Zero-initialised it refuses every request. */
class Heap {
public:
    /**
     * @brief Start empty over [base, base + max_bytes).
     * @param base Page aligned. @param max_bytes Whole pages.
     * @return false if the window or the callbacks are unusable.
     */
    bool init(uint64_t base, size_t max_bytes, const HeapBacking& backing);

    /**
     * @brief Allocate size bytes at a multiple of alignment (a power of two;
     * less than 16 counts as 16).
     * @param error Receives CorruptHeader, or Ok. A null result with Ok means a
     *              zero or impossible request, or no memory.
     */
    void* allocate(size_t size, size_t alignment, HeapError& error);

    /** @brief Release a block. Null is accepted. Nothing changes on error. */
    HeapError free(void* pointer);

    /** @brief Walk every block. @param stats Filled as far as the walk got. */
    HeapError check(HeapStats& stats) const;

    /** @brief @return Bytes backed by pages. */
    size_t mapped_bytes() const { return m_end - m_base; }

private:
    struct Header;
    struct Fit;

    bool grow(size_t bytes);
    void* carve(const Fit& fit, size_t size);

    uint64_t m_base = 0;
    uint64_t m_end = 0;   /**< First unmapped byte. */
    uint64_t m_limit = 0; /**< End of the window. */
    HeapBacking m_backing{};
};

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_HEAP_CORE_H */
