/**
 * @file    src/memory/heap_core.cpp
 * @brief   Splitting, coalescing, alignment and misuse detection.
 * @usage   No globals or privileged instructions; exercised by host tests.
 *
 * Copyright (c) 2026 Muhammad Nouraei.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/lib/string.h>

#include "heap_block.h"

namespace chicken::memory {

using namespace heap_detail;

namespace {

/* --- Private Helpers --- */

uint8_t* bytes_at(uint64_t address) { return reinterpret_cast<uint8_t*>(address); }

// Depends on the position, so a run of one byte value cannot match it.
uint8_t canary(uint64_t address) {
    return static_cast<uint8_t>(0xA5 ^ (address * 0x3B));
}

template <typename Header>
void store(uint64_t address, uint64_t size, uint64_t requested, uint64_t state) {
    Header& header = *reinterpret_cast<Header*>(address);
    header = {size, requested, state, hash(address, size, requested, state)};
}

bool tail_intact(uint64_t block, uint64_t size, uint64_t requested) {
    for (uint64_t at = block + HEAP_HEADER_SIZE + requested; at < block + size; ++at) {
        if (*bytes_at(at) != canary(at)) {
            return false;
        }
    }
    return true;
}

} // namespace

/* --- Public API --- */

bool Heap::init(uint64_t base, size_t max_bytes, const HeapBacking& backing) {
    if (base == 0 || base % HEAP_PAGE_SIZE != 0 || max_bytes < HEAP_PAGE_SIZE ||
        max_bytes % HEAP_PAGE_SIZE != 0 || max_bytes > UINT64_MAX - base ||
        backing.map_page == nullptr || backing.unmap_page == nullptr) {
        return false;
    }
#ifndef HEAP_PARANOID
    if (max_bytes > HeapIndex::MAX_BYTES ||
        footprint(max_bytes) > UINT64_MAX - base) {
        return false;
    }
    m_index.init(base + max_bytes + HEAP_PAGE_SIZE, max_bytes);
#endif
    m_base = m_end = base;
    m_limit = base + max_bytes;
    m_backing = backing;
    return true;
}

bool Heap::grow(size_t bytes) {
    const auto unmap = [this](size_t done) {
        while (done != 0) {
            done -= HEAP_PAGE_SIZE;
            m_backing.unmap_page(m_backing.context, m_end + done);
        }
    };
    for (size_t done = 0; done < bytes; done += HEAP_PAGE_SIZE) {
        if (!m_backing.map_page(m_backing.context, m_end + done)) {
            unmap(done);
            return false;
        }
    }
#ifndef HEAP_PARANOID
    // The index for the new pages is part of the same step.
    if (!m_index.grow(m_end - m_base, m_end - m_base + bytes, m_backing)) {
        unmap(bytes);
        return false;
    }
#endif
    memset(bytes_at(m_end), HEAP_POISON, bytes);
    m_end += bytes;
    return true;
}

void* Heap::carve(const Fit& fit, size_t size) {
    const uint64_t need = round_up(HEAP_HEADER_SIZE + size + HEAP_TAIL_MIN,
                                   HEAP_ALIGNMENT);
    const uint64_t used = fit.block + fit.gap;
    uint64_t used_size = fit.size - fit.gap;
    uint64_t rest = 0;
    if (fit.gap != 0) {
        store<Header>(fit.block, fit.gap, 0, STATE_FREE);
        block_added(used);
    }
    // A remainder too small to be a block stays here, under the canary.
    if (used_size - need >= HEAP_MIN_BLOCK) {
        rest = used_size - need;
        store<Header>(used + need, rest, 0, STATE_FREE);
        block_added(used + need);
        used_size = need;
    }
    store<Header>(used, used_size, size, STATE_USED);
    for (uint64_t at = used + HEAP_HEADER_SIZE + size; at < used + used_size; ++at) {
        *bytes_at(at) = canary(at);
    }
    if (fit.gap != 0) {
        free_added(fit.block, fit.gap);
    }
    if (rest != 0) {
        free_added(used + need, rest);
    }
    free_removed(fit.block, fit.size);
    return bytes_at(used + HEAP_HEADER_SIZE);
}

void* Heap::allocate(size_t size, size_t alignment, HeapError& error) {
    error = HeapError::Ok;
    const uint64_t window = m_limit - m_base;
    // Bounding both by the window keeps every sum below from overflowing.
    if (size == 0 || alignment == 0 || (alignment & (alignment - 1)) != 0 ||
        size > window || alignment > window) {
        return nullptr;
    }
    if (alignment < HEAP_ALIGNMENT) {
        alignment = HEAP_ALIGNMENT;
    }
    const uint64_t need = round_up(HEAP_HEADER_SIZE + size + HEAP_TAIL_MIN,
                                   HEAP_ALIGNMENT);

    Search search{};
    if (!find_free(need, alignment, search)) {
        error = HeapError::CorruptHeader;
        return nullptr;
    }
    if (search.found) {
        return carve(search.fit, size);
    }

    // Grow. A free block at the end counts towards the request, and the
    // padding in front of an aligned payload is part of what is needed.
    const uint64_t start = search.fit.block;
    const uint64_t gap = front_gap(start, alignment);
    if (gap > m_limit - start || need > m_limit - start - gap) {
        return nullptr;
    }
    const uint64_t least = round_up(start + gap + need - m_end, HEAP_PAGE_SIZE);
    uint64_t step = least > HEAP_GROW_STEP ? least : HEAP_GROW_STEP;
    if (step > m_limit - m_end) {
        step = m_limit - m_end;
    }
    if (!grow(step)) {
        if (step == least || !grow(least)) {
            return nullptr;
        }
        step = least;
    }
    const uint64_t total = m_end - start;
    store<Header>(start, total, 0, STATE_FREE);
    if (search.fit.size == 0) {
        block_added(start);
    }
    free_added(start, total);
    return carve({start, total, gap}, size);
}

HeapError Heap::free(void* pointer) {
    if (pointer == nullptr) {
        return HeapError::Ok;
    }
    const uint64_t address = reinterpret_cast<uint64_t>(pointer);
    if (address < m_base || address >= m_limit) {
        return HeapError::OutsideHeap;
    }
    // Decided without reading: nothing above m_end is mapped.
    if (address >= m_end || address % HEAP_ALIGNMENT != 0 ||
        address - m_base < HEAP_HEADER_SIZE) {
        return HeapError::NotAllocation;
    }

    Block found{};
    if (!locate(address, found)) {
        return HeapError::CorruptHeader;
    }
    const uint64_t block = found.start;
    const bool at_payload = address == block + HEAP_HEADER_SIZE;
    if (found.free) {
        if (at_payload) {
            return HeapError::DoubleFree;
        }
        // Only now is it worth looking for a header that was merged away.
        const uint64_t old = address - HEAP_HEADER_SIZE;
        if (address < block + HEAP_HEADER_SIZE || old <= block) {
            return HeapError::NotAllocation;
        }
        const Header& merged = *reinterpret_cast<const Header*>(old);
        return merged.state == STATE_MERGED &&
                       merged.check == hash(old, merged.size, merged.requested,
                                            merged.state)
                   ? HeapError::DoubleFree
                   : HeapError::NotAllocation;
    }
    if (!at_payload) {
        return HeapError::NotAllocation;
    }
    if (!tail_intact(block, found.size, found.requested)) {
        return HeapError::Overrun;
    }

    // Validate the neighbour before changing anything.
    const uint64_t next = block + found.size;
    Header next_header{};
#ifdef HEAP_PARANOID
    if (next < m_end && !load(next, m_end, next_header)) {
#else
    if (next < m_end && !load_indexed(next, next_header)) {
#endif
        return HeapError::CorruptHeader;
    }
    uint64_t start = block;
    uint64_t total = found.size;
    const bool merge_next = next < m_end && next_header.state == STATE_FREE;
    const bool merge_previous = found.previous != 0 && found.previous_free;
    memset(bytes_at(block + HEAP_HEADER_SIZE), HEAP_POISON,
           found.size - HEAP_HEADER_SIZE);
    if (merge_next) {
        store<Header>(next, next_header.size, 0, STATE_MERGED);
        block_removed(next);
        total += next_header.size;
    }
    if (merge_previous) {
        store<Header>(block, found.size, 0, STATE_MERGED);
        block_removed(block);
        start = found.previous;
        total += found.previous_size;
    }
    store<Header>(start, total, 0, STATE_FREE);
    // The merged block first, so a page it starts in need not be searched.
    free_added(start, total);
    if (merge_next) {
        free_removed(next, next_header.size);
    }
    return HeapError::Ok;
}

HeapError Heap::check(HeapStats& stats) const {
    stats = {};
    stats.mapped_bytes = mapped_bytes();
    bool previous_free = false;
    Header header{};
    for (uint64_t at = m_base; at < m_end; at += header.size) {
        if (!load(at, m_end, header)) {
            return HeapError::CorruptHeader;
        }
        const bool is_free = header.state == STATE_FREE;
        if (is_free && previous_free) {
            return HeapError::CorruptHeader; // coalescing was missed
        }
        previous_free = is_free;
        if (is_free) {
            ++stats.free_blocks;
            stats.free_bytes += header.size;
        } else if (tail_intact(at, header.size, header.requested)) {
            ++stats.used_blocks;
        } else {
            return HeapError::Overrun;
        }
    }
#ifndef HEAP_PARANOID
    if (!index_matches()) {
        return HeapError::CorruptHeader;
    }
#endif
    return HeapError::Ok;
}

} // namespace chicken::memory
