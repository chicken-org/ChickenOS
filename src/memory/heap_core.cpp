/**
 * @file    src/memory/heap_core.cpp
 * @brief   Splitting, coalescing, alignment and misuse detection.
 * @usage   No globals or privileged instructions; exercised by host tests.
 *
 * Copyright (c) 2026 Muhammad Nouraei.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/lib/string.h>
#include <chicken/memory/heap_core.h>

namespace chicken::memory {

struct Heap::Header {
    uint64_t size;      /**< Whole block. */
    uint64_t requested; /**< Payload bytes asked for; 0 unless used. */
    uint64_t state;
    uint64_t check;     /**< Hash of the address and the fields above. */
};

/** Where a request would sit inside a free block. */
struct Heap::Fit {
    uint64_t block; /**< The free block. */
    uint64_t size;  /**< Its size. */
    uint64_t gap;   /**< Bytes to split off in front, 0 or a valid block. */
};

namespace {

/* --- Internal Constants --- */

constexpr uint64_t STATE_USED = 0x55534544424C4B31ull;
constexpr uint64_t STATE_FREE = 0x46524545424C4B32ull;
/** A header absorbed by a neighbour; only used to recognise a double free. */
constexpr uint64_t STATE_MERGED = 0x4D524744424C4B33ull;

/* --- Private Helpers --- */

uint8_t* bytes_at(uint64_t address) { return reinterpret_cast<uint8_t*>(address); }

// Not secret, only unlikely to appear by accident or survive a stray write.
uint64_t hash(uint64_t address, uint64_t size, uint64_t requested, uint64_t state) {
    uint64_t value = 0x9E3779B97F4A7C15ull;
    const uint64_t words[] = {address, size, requested, state};
    for (const uint64_t word : words) {
        value = (value ^ word) * 0xBF58476D1CE4E5B9ull;
        value ^= value >> 31;
    }
    return value;
}

// Depends on the position, so a run of one byte value cannot match it.
uint8_t canary(uint64_t address) {
    return static_cast<uint8_t>(0xA5 ^ (address * 0x3B));
}

uint64_t round_up(uint64_t value, uint64_t step) {
    return (value + step - 1) & ~(step - 1);
}

/**
 * Bytes to leave in front so that the payload is aligned. A gap too small to be
 * a block moves on to the next aligned address.
 */
uint64_t front_gap(uint64_t block, uint64_t alignment) {
    uint64_t payload = round_up(block + HEAP_HEADER_SIZE, alignment);
    while (payload - HEAP_HEADER_SIZE != block &&
           payload - HEAP_HEADER_SIZE - block < HEAP_MIN_BLOCK) {
        payload += alignment;
    }
    return payload - HEAP_HEADER_SIZE - block;
}

template <typename Header>
void store(uint64_t address, uint64_t size, uint64_t requested, uint64_t state) {
    Header& header = *reinterpret_cast<Header*>(address);
    header = {size, requested, state, hash(address, size, requested, state)};
}

/** Copy a header out and accept it only if every field makes sense. */
template <typename Header>
bool load(uint64_t address, uint64_t end, Header& out) {
    out = *reinterpret_cast<const Header*>(address);
    if (out.check != hash(address, out.size, out.requested, out.state) ||
        out.size < HEAP_MIN_BLOCK || out.size % HEAP_ALIGNMENT != 0 ||
        out.size > end - address) {
        return false;
    }
    // What is left must be nothing or hold another block, so that no walk ever
    // reads a header that runs past the mapped end.
    const uint64_t rest = end - address - out.size;
    if (rest != 0 && rest < HEAP_MIN_BLOCK) {
        return false;
    }
    if (out.state == STATE_USED) {
        return out.requested != 0 &&
               out.requested <= out.size - HEAP_HEADER_SIZE - HEAP_TAIL_MIN;
    }
    return out.state == STATE_FREE && out.requested == 0;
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
    m_base = m_end = base;
    m_limit = base + max_bytes;
    m_backing = backing;
    return true;
}

bool Heap::grow(size_t bytes) {
    for (size_t done = 0; done < bytes; done += HEAP_PAGE_SIZE) {
        if (!m_backing.map_page(m_backing.context, m_end + done)) {
            while (done != 0) {
                done -= HEAP_PAGE_SIZE;
                m_backing.unmap_page(m_backing.context, m_end + done);
            }
            return false;
        }
    }
    memset(bytes_at(m_end), HEAP_POISON, bytes);
    m_end += bytes;
    return true;
}

void* Heap::carve(const Fit& fit, size_t size) {
    const uint64_t need = round_up(HEAP_HEADER_SIZE + size + HEAP_TAIL_MIN,
                                   HEAP_ALIGNMENT);
    const uint64_t used = fit.block + fit.gap;
    uint64_t used_size = fit.size - fit.gap;
    if (fit.gap != 0) {
        store<Header>(fit.block, fit.gap, 0, STATE_FREE);
    }
    // A remainder too small to be a block stays here, under the canary.
    if (used_size - need >= HEAP_MIN_BLOCK) {
        store<Header>(used + need, used_size - need, 0, STATE_FREE);
        used_size = need;
    }
    store<Header>(used, used_size, size, STATE_USED);
    for (uint64_t at = used + HEAP_HEADER_SIZE + size; at < used + used_size; ++at) {
        *bytes_at(at) = canary(at);
    }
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

    uint64_t last = 0;
    Header last_header{};
    for (uint64_t at = m_base; at < m_end; at += last_header.size) {
        if (!load(at, m_end, last_header)) {
            error = HeapError::CorruptHeader;
            return nullptr;
        }
        last = at;
        if (last_header.state != STATE_FREE) {
            continue;
        }
        const uint64_t gap = front_gap(at, alignment);
        if (gap <= last_header.size && need <= last_header.size - gap) {
            return carve({at, last_header.size, gap}, size);
        }
    }

    // Grow. A free block at the end counts towards the request, and the
    // padding in front of an aligned payload is part of what is needed.
    const bool tail_free = last != 0 && last_header.state == STATE_FREE;
    const uint64_t start = tail_free ? last : m_end;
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

    uint64_t block = m_base;
    uint64_t previous = 0;
    Header header{};
    Header previous_header{};
    for (;;) {
        if (!load(block, m_end, header)) {
            return HeapError::CorruptHeader;
        }
        if (address < block + header.size) {
            break;
        }
        previous = block;
        previous_header = header;
        block += header.size;
        if (block >= m_end) {
            return HeapError::CorruptHeader;
        }
    }

    const bool at_payload = address == block + HEAP_HEADER_SIZE;
    if (header.state == STATE_FREE) {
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
    if (!tail_intact(block, header.size, header.requested)) {
        return HeapError::Overrun;
    }

    // Validate the neighbour before changing anything.
    const uint64_t next = block + header.size;
    Header next_header{};
    if (next < m_end && !load(next, m_end, next_header)) {
        return HeapError::CorruptHeader;
    }
    uint64_t start = block;
    uint64_t total = header.size;
    memset(bytes_at(block + HEAP_HEADER_SIZE), HEAP_POISON,
           header.size - HEAP_HEADER_SIZE);
    if (next < m_end && next_header.state == STATE_FREE) {
        store<Header>(next, next_header.size, 0, STATE_MERGED);
        total += next_header.size;
    }
    if (previous != 0 && previous_header.state == STATE_FREE) {
        store<Header>(block, header.size, 0, STATE_MERGED);
        start = previous;
        total += previous_header.size;
    }
    store<Header>(start, total, 0, STATE_FREE);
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
    return HeapError::Ok;
}

} // namespace chicken::memory
