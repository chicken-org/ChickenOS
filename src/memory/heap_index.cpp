/**
 * @file    src/memory/heap_index.cpp
 * @brief   The block-start bitmap and the per-page free sizes.
 * @usage   No globals or privileged instructions. Empty with HEAP_PARANOID.
 *
 * Copyright (c) 2026 Muhammad Nouraei.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/lib/string.h>
#include <chicken/memory/heap_core.h>
#include <chicken/memory/heap_index.h>

#ifndef HEAP_PARANOID

namespace chicken::memory {

namespace {

/* --- Internal Constants --- */

/** Block bytes one page of each array covers. */
constexpr size_t BITMAP_PAGE_COVERS = HeapIndex::PAGE * 8 * HeapIndex::GRANULE;
constexpr size_t LEAF_PAGE_COVERS =
    HeapIndex::PAGE / sizeof(uint32_t) * HeapIndex::PAGE;

/* --- Private Helpers --- */

size_t pages_for(size_t bytes, size_t covers) { return (bytes + covers - 1) / covers; }

void unmap_pages(const HeapBacking& backing, uint64_t array, size_t from, size_t to) {
    while (to != from) {
        --to;
        backing.unmap_page(backing.context, array + to * HeapIndex::PAGE);
    }
}

/** Map and clear pages [from, to) of one array; all or nothing. */
bool map_pages(const HeapBacking& backing, uint64_t array, size_t from, size_t to) {
    for (size_t i = from; i < to; ++i) {
        const uint64_t at = array + i * HeapIndex::PAGE;
        if (!backing.map_page(backing.context, at)) {
            unmap_pages(backing, array, from, i);
            return false;
        }
        memset(reinterpret_cast<void*>(at), 0, HeapIndex::PAGE);
    }
    return true;
}

uint32_t largest(const uint32_t* values, size_t count) {
    uint32_t out = 0;
    for (size_t i = 0; i < count; ++i) {
        out = values[i] > out ? values[i] : out;
    }
    return out;
}

} // namespace

/* --- Public API --- */

void HeapIndex::init(uint64_t at, size_t area) {
    m_bits = at;
    m_leaves = at + bitmap_bytes(area);
    // Element by element: a temporary copy would not fit on the kernel stack.
    for (uint32_t& value : m_middle) {
        value = 0;
    }
    for (uint32_t& value : m_top) {
        value = 0;
    }
}

bool HeapIndex::grow(size_t from, size_t to, const HeapBacking& backing) {
    const size_t bits_from = pages_for(from, BITMAP_PAGE_COVERS);
    const size_t bits_to = pages_for(to, BITMAP_PAGE_COVERS);
    if (!map_pages(backing, m_bits, bits_from, bits_to)) {
        return false;
    }
    if (!map_pages(backing, m_leaves, pages_for(from, LEAF_PAGE_COVERS),
                   pages_for(to, LEAF_PAGE_COVERS))) {
        unmap_pages(backing, m_bits, bits_from, bits_to);
        return false;
    }
    return true;
}

void HeapIndex::set(size_t offset) {
    const size_t bit = offset / GRANULE;
    bits()[bit / 64] |= 1ull << bit % 64;
}

void HeapIndex::clear(size_t offset) {
    const size_t bit = offset / GRANULE;
    bits()[bit / 64] &= ~(1ull << bit % 64);
}

bool HeapIndex::has(size_t offset) const {
    const size_t bit = offset / GRANULE;
    return (bits()[bit / 64] >> bit % 64 & 1) != 0;
}

size_t HeapIndex::first_from(size_t offset, size_t end) const {
    const size_t bit = offset / GRANULE;
    const size_t stop = end / GRANULE;
    if (bit >= stop) {
        return NONE;
    }
    size_t word = bit / 64;
    uint64_t value = bits()[word] & (~0ull << bit % 64);
    while (value == 0) {
        if (++word * 64 >= stop) {
            return NONE;
        }
        value = bits()[word];
    }
    const size_t found = word * 64 + static_cast<size_t>(__builtin_ctzll(value));
    return found < stop ? found * GRANULE : NONE;
}

size_t HeapIndex::last_upto(size_t offset) const {
    const size_t bit = offset / GRANULE;
    size_t word = bit / 64;
    uint64_t value = bits()[word] & (~0ull >> (63 - bit % 64));
    while (value == 0) {
        if (word == 0) {
            return NONE;
        }
        value = bits()[--word];
    }
    return (word * 64 + 63 - static_cast<size_t>(__builtin_clzll(value))) * GRANULE;
}

size_t HeapIndex::count(size_t mapped) const {
    const size_t words = pages_for(mapped, BITMAP_PAGE_COVERS) * (PAGE / 8);
    size_t out = 0;
    for (size_t i = 0; i < words; ++i) {
        // Clear one set bit at a time: no libgcc popcount in the kernel.
        for (uint64_t value = bits()[i]; value != 0; value &= value - 1) {
            ++out;
        }
    }
    return out;
}

void HeapIndex::set_page_max(size_t page, uint32_t value) {
    uint32_t& leaf = leaves()[page];
    const uint32_t old = leaf;
    if (old == value) {
        return;
    }
    leaf = value;
    uint32_t& middle = m_middle[page / FAN];
    if (value > middle) {
        middle = value;
    } else if (old == middle) {
        // A leaf page holds 1024 entries, so the whole group is mapped.
        middle = largest(leaves() + page / FAN * FAN, FAN);
    }
    uint32_t& top = m_top[page / FAN / FAN];
    top = middle > top ? middle : largest(m_middle + page / FAN / FAN * FAN, FAN);
}

size_t HeapIndex::find_page(size_t from, uint64_t need) const {
    size_t page = from;
    while (page < FAN * FAN * FAN) {
        if (m_top[page / FAN / FAN] < need) {
            page = (page / FAN / FAN + 1) * FAN * FAN;
        } else if (m_middle[page / FAN] < need) {
            page = (page / FAN + 1) * FAN;
        } else if (leaves()[page] < need) {
            ++page;
        } else {
            return page;
        }
    }
    return NONE;
}

bool HeapIndex::summaries_match(size_t mapped) const {
    // Every entry of a mapped leaf page, including those past the block area.
    const size_t pages = pages_for(mapped, LEAF_PAGE_COVERS) * (PAGE / sizeof(uint32_t));
    for (size_t i = 0; i < FAN * FAN; ++i) {
        const uint32_t want = i * FAN < pages ? largest(leaves() + i * FAN, FAN) : 0;
        if (m_middle[i] != want) {
            return false;
        }
    }
    for (size_t i = 0; i < FAN; ++i) {
        if (m_top[i] != largest(m_middle + i * FAN, FAN)) {
            return false;
        }
    }
    return true;
}

} // namespace chicken::memory

#endif /* HEAP_PARANOID */
