/**
 * @file    src/memory/heap_walk.cpp
 * @brief   HEAP_PARANOID lookups: walk and validate every block on each call.
 * @usage   `make iso HEAP_PARANOID=1`. Empty in a normal build.
 *
 * Copyright (c) 2026 Muhammad Nouraei.
 * SPDX-License-Identifier: Apache-2.0
 */
#include "heap_block.h"

#ifdef HEAP_PARANOID

namespace chicken::memory {

using namespace heap_detail;

bool Heap::find_free(uint64_t need, uint64_t alignment, Search& out) const {
    uint64_t last = 0;
    Header header{};
    for (uint64_t at = m_base; at < m_end; at += header.size) {
        if (!load(at, m_end, header)) {
            return false;
        }
        last = at;
        if (header.state != STATE_FREE) {
            continue;
        }
        const uint64_t gap = front_gap(at, alignment);
        if (gap <= header.size && need <= header.size - gap) {
            out = {true, {at, header.size, gap}};
            return true;
        }
    }
    // No fit: describe the free block that growing would extend, if any.
    if (last != 0 && header.state == STATE_FREE) {
        out = {false, {last, header.size, 0}};
    } else {
        out = {false, {m_end, 0, 0}};
    }
    return true;
}

bool Heap::locate(uint64_t address, Block& out) const {
    out = {};
    out.start = m_base;
    Header header{};
    for (;;) {
        if (!load(out.start, m_end, header)) {
            return false;
        }
        if (address < out.start + header.size) {
            break;
        }
        out.previous = out.start;
        out.previous_size = header.size;
        out.previous_free = header.state == STATE_FREE;
        out.start += header.size;
        if (out.start >= m_end) {
            return false;
        }
    }
    out.size = header.size;
    out.requested = header.requested;
    out.free = header.state == STATE_FREE;
    return true;
}

} // namespace chicken::memory

#endif /* HEAP_PARANOID */
