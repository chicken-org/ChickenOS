/**
 * @file    include/chicken/memory/heap_index.h
 * @brief   Where blocks start and how large the free ones in each page are.
 * @usage   Part of the heap core; not used when built with HEAP_PARANOID.
 *
 * Copyright (c) 2026 Muhammad Nouraei.
 * SPDX-License-Identifier: Apache-2.0
 *
 * The index sits above the block area, behind an unmapped guard page:
 *
 *   [ block area | guard | start bitmap | largest free size per page ]
 *
 * Both parts are mapped as the block area grows. Nothing here reads a header;
 * the core checks what the index says against the headers before using it.
 */
#ifndef CHICKEN_MEMORY_HEAP_INDEX_H
#define CHICKEN_MEMORY_HEAP_INDEX_H

#include <stddef.h>
#include <stdint.h>

namespace chicken::memory {

struct HeapBacking;

class HeapIndex {
public:
    /** @brief "No such offset or page". */
    static constexpr size_t NONE = SIZE_MAX;
    /** @brief A page whose largest free size has to be found out again. */
    static constexpr uint32_t UNKNOWN = UINT32_MAX;
    /** @brief Largest block area the two summary levels cover. */
    static constexpr size_t MAX_BYTES = 1ull << 30;

    static constexpr size_t PAGE = 4096;
    static constexpr size_t GRANULE = 16; /**< One bit each. */

    /** @brief @return Bytes of bitmap for a block area, in whole pages. */
    static constexpr size_t bitmap_bytes(size_t area) {
        return round(area / (GRANULE * 8));
    }
    /** @brief @return Bytes of per-page sizes for a block area, in whole pages. */
    static constexpr size_t leaf_bytes(size_t area) {
        return round(area / PAGE * sizeof(uint32_t));
    }

    /** @brief Forget everything and place the arrays at `at`. */
    void init(uint64_t at, size_t area);

    /**
     * @brief Map and clear what covering `to` bytes of blocks needs beyond
     * `from`. @return false, with nothing changed, if a page could not be had.
     */
    bool grow(size_t from, size_t to, const HeapBacking& backing);

    /* Offsets are from the start of the block area and multiples of 16. */
    void set(size_t offset);
    void clear(size_t offset);
    bool has(size_t offset) const;
    /** @brief @return The first start at or after `offset` and below `end`. */
    size_t first_from(size_t offset, size_t end) const;
    /** @brief @return The last start at or before `offset`. */
    size_t last_upto(size_t offset) const;
    /** @brief @return Starts recorded in the bitmap mapped for `mapped` bytes. */
    size_t count(size_t mapped) const;

    uint32_t page_max(size_t page) const { return leaves()[page]; }
    void set_page_max(size_t page, uint32_t value);
    /** @brief @return The first page from `from` with a value of at least need. */
    size_t find_page(size_t from, uint64_t need) const;
    /** @brief @return true if both summary levels agree with the pages. */
    bool summaries_match(size_t mapped) const;

private:
    static constexpr size_t FAN = 64;

    static constexpr size_t round(size_t bytes) {
        return (bytes + PAGE - 1) / PAGE * PAGE;
    }
    uint64_t* bits() const { return reinterpret_cast<uint64_t*>(m_bits); }
    uint32_t* leaves() const { return reinterpret_cast<uint32_t*>(m_leaves); }

    uint64_t m_bits = 0;
    uint64_t m_leaves = 0;
    uint32_t m_middle[FAN * FAN] = {}; /**< Largest of 64 pages. */
    uint32_t m_top[FAN] = {};          /**< Largest of 64 of those. */
};

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_HEAP_INDEX_H */
