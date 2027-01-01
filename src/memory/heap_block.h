/**
 * @file    src/memory/heap_block.h
 * @brief   The block layout, shared by the files of the heap core.
 * @usage   Private to src/memory/heap_*.cpp.
 *
 * Copyright (c) 2026 Muhammad Nouraei.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_SRC_MEMORY_HEAP_BLOCK_H
#define CHICKEN_SRC_MEMORY_HEAP_BLOCK_H

#include <chicken/memory/heap_core.h>

#ifdef CHICKEN_HEAP_COUNT
/** Defined by the benchmark, which reports how much each call reads. */
extern uint64_t g_heap_headers_read;
#endif

namespace chicken::memory {

struct Heap::Header {
    uint64_t size;      /**< Whole block. */
    uint64_t requested; /**< Payload bytes asked for; 0 unless used. */
    uint64_t state;
    uint64_t check;     /**< Hash of the address and the fields above. */
};

namespace heap_detail {

/* --- Internal Constants --- */

constexpr uint64_t STATE_USED = 0x55534544424C4B31ull;
constexpr uint64_t STATE_FREE = 0x46524545424C4B32ull;
/** A header absorbed by a neighbour; only used to recognise a double free. */
constexpr uint64_t STATE_MERGED = 0x4D524744424C4B33ull;

/* --- Private Helpers --- */

// Not secret, only unlikely to appear by accident or survive a stray write.
inline uint64_t hash(uint64_t address, uint64_t size, uint64_t requested,
                     uint64_t state) {
    uint64_t value = 0x9E3779B97F4A7C15ull;
    const uint64_t words[] = {address, size, requested, state};
    for (const uint64_t word : words) {
        value = (value ^ word) * 0xBF58476D1CE4E5B9ull;
        value ^= value >> 31;
    }
    return value;
}

inline uint64_t round_up(uint64_t value, uint64_t step) {
    return (value + step - 1) & ~(step - 1);
}

/**
 * Bytes to leave in front so that the payload is aligned. A gap too small to be
 * a block moves on to the next aligned address.
 */
inline uint64_t front_gap(uint64_t block, uint64_t alignment) {
    uint64_t payload = round_up(block + HEAP_HEADER_SIZE, alignment);
    while (payload - HEAP_HEADER_SIZE != block &&
           payload - HEAP_HEADER_SIZE - block < HEAP_MIN_BLOCK) {
        payload += alignment;
    }
    return payload - HEAP_HEADER_SIZE - block;
}

/** Copy a header out and accept it only if every field makes sense. */
template <typename Header>
bool load(uint64_t address, uint64_t end, Header& out) {
#ifdef CHICKEN_HEAP_COUNT
    ++g_heap_headers_read;
#endif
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

} // namespace heap_detail

} // namespace chicken::memory

#endif /* CHICKEN_SRC_MEMORY_HEAP_BLOCK_H */
