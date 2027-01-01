/**
 * @file    src/memory/heap_lookup.cpp
 * @brief   Finds blocks through the index, and keeps the index up to date.
 * @usage   The normal build. Empty with HEAP_PARANOID.
 *
 * Copyright (c) 2026 Muhammad Nouraei.
 * SPDX-License-Identifier: Apache-2.0
 *
 * The index only says where to look. Every header used is validated, and one
 * that disagrees with the index is reported as corrupted.
 */
#include "heap_block.h"

#ifndef HEAP_PARANOID

namespace chicken::memory {

using namespace heap_detail;

/* --- Lookups --- */

/**
 * A valid header where the index has a start, and the next start exactly where
 * the header says the block ends: none missing and none in between.
 */
bool Heap::load_indexed(uint64_t at, Header& out) const {
    const size_t offset = at - m_base;
    const size_t end = m_end - m_base;
    // A damaged bit could point where less than a block is left to read.
    if (end - offset < HEAP_MIN_BLOCK || !m_index.has(offset) ||
        !load(at, m_end, out)) {
        return false;
    }
    const size_t next = offset + out.size;
    const size_t found = m_index.first_from(offset + HEAP_ALIGNMENT, end);
    return next == end ? found == HeapIndex::NONE : found == next;
}

// Pages are tried in address order, so this is the same first fit as a walk.
bool Heap::find_free(uint64_t need, uint64_t alignment, Search& out) const {
    const size_t end = m_end - m_base;
    Header header{};
    for (size_t page = m_index.find_page(0, need); page != HeapIndex::NONE;
         page = m_index.find_page(page + 1, need)) {
        const size_t stop = (page + 1) * HEAP_PAGE_SIZE;
        const size_t first = m_index.first_from(page * HEAP_PAGE_SIZE, end);
        uint64_t seen = 0;
        for (size_t at = first; at < stop && at < end; at += header.size) {
            if (!load_indexed(m_base + at, header)) {
                return false;
            }
            if (header.state != STATE_FREE) {
                continue;
            }
            seen = header.size > seen ? header.size : seen;
            const uint64_t gap = front_gap(m_base + at, alignment);
            if (gap <= header.size && need <= header.size - gap) {
                out = {true, {m_base + at, header.size, gap}};
                return header.size <= m_index.page_max(page);
            }
        }
        if (seen != m_index.page_max(page)) {
            return false;
        }
    }
    out = {false, {m_end, 0, 0}};
    if (end == 0) {
        return true;
    }
    const size_t last = m_index.last_upto(end - HEAP_ALIGNMENT);
    if (last == HeapIndex::NONE || !load_indexed(m_base + last, header) ||
        last + header.size != end) {
        return false;
    }
    if (header.state == STATE_FREE) {
        out.fit = {m_base + last, header.size, 0};
    }
    return true;
}

bool Heap::locate(uint64_t address, Block& out) const {
    out = {};
    const size_t offset = address - m_base;
    // A real payload has its header just below; anything else has to search.
    size_t start = offset - HEAP_HEADER_SIZE;
    if (!m_index.has(start)) {
        start = m_index.last_upto(offset);
    }
    Header header{};
    if (start == HeapIndex::NONE || !load_indexed(m_base + start, header) ||
        offset >= start + header.size) {
        return false;
    }
    out.start = m_base + start;
    out.size = header.size;
    out.requested = header.requested;
    out.free = header.state == STATE_FREE;
    // The block in front matters only if this call is going to merge.
    if (out.free || offset != start + HEAP_HEADER_SIZE || start == 0) {
        return true;
    }
    // load_indexed() already implies that it ends here; checked all the same.
    const size_t previous = m_index.last_upto(start - HEAP_ALIGNMENT);
    if (previous == HeapIndex::NONE || !load_indexed(m_base + previous, header) ||
        previous + header.size != start) {
        return false;
    }
    out.previous = m_base + previous;
    out.previous_size = header.size;
    out.previous_free = header.state == STATE_FREE;
    return true;
}

/* --- Updates --- */

void Heap::block_added(uint64_t at) { m_index.set(at - m_base); }

void Heap::block_removed(uint64_t at) { m_index.clear(at - m_base); }

void Heap::free_added(uint64_t at, uint64_t size) {
    const size_t page = (at - m_base) / HEAP_PAGE_SIZE;
    if (size > m_index.page_max(page)) {
        m_index.set_page_max(page, static_cast<uint32_t>(size));
    }
}

/** Call once the headers and bits describe the heap without the old block. */
void Heap::free_removed(uint64_t at, uint64_t size) {
    const size_t page = (at - m_base) / HEAP_PAGE_SIZE;
    if (size < m_index.page_max(page)) {
        return; // a larger one is still there
    }
    const size_t end = m_end - m_base;
    const size_t stop = (page + 1) * HEAP_PAGE_SIZE;
    uint32_t largest = 0;
    Header header{};
    for (size_t b = m_index.first_from(page * HEAP_PAGE_SIZE, end);
         b < stop && b < end; b += header.size) {
        if (!load_indexed(m_base + b, header)) {
            // Damage elsewhere in the page: have the next search report it.
            largest = HeapIndex::UNKNOWN;
            break;
        }
        if (header.state == STATE_FREE && header.size > largest) {
            largest = static_cast<uint32_t>(header.size);
        }
    }
    m_index.set_page_max(page, largest);
}

/* --- Consistency --- */

/** Exactly one bit per block and the right size for every page. */
bool Heap::index_matches() const {
    const size_t end = m_end - m_base;
    size_t blocks = 0;
    size_t page = 0;
    uint64_t largest = 0;
    Header header{};
    for (size_t at = 0; at < end; at += header.size) {
        if (!load_indexed(m_base + at, header)) {
            return false;
        }
        ++blocks;
        // Close every page before this block's, including ones none start in.
        for (; page < at / HEAP_PAGE_SIZE; ++page, largest = 0) {
            if (m_index.page_max(page) != largest) {
                return false;
            }
        }
        if (header.state == STATE_FREE && header.size > largest) {
            largest = header.size;
        }
    }
    for (; page < end / HEAP_PAGE_SIZE; ++page, largest = 0) {
        if (m_index.page_max(page) != largest) {
            return false;
        }
    }
    return m_index.count(end) == blocks && m_index.summaries_match(end);
}

} // namespace chicken::memory

#endif /* HEAP_PARANOID */
