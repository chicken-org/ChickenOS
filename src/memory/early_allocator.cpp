/**
 * @file    src/memory/early_allocator.cpp
 * @brief   Linear allocation from a fixed pool, through the HHDM.
 * @usage   Initialised after the PMM, which owns the pool's frames.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/early_allocator.h>
#include <chicken/memory/hhdm.h>
#include <chicken/memory/pmm.h>

namespace chicken::memory {

namespace {

/* --- Internal Constants --- */

uint64_t next_free = 0; // virtual
uint64_t region_end = 0;
uint64_t pool_size = 0;

/* --- Private Helpers --- */

bool align_up(uint64_t value, uint64_t alignment, uint64_t& out) {
    if (value > UINT64_MAX - (alignment - 1)) {
        return false;
    }
    out = (value + alignment - 1) & ~(alignment - 1);
    return true;
}

} // namespace

/* --- Public API --- */

bool early_allocator_init_pool(void* start, uint64_t length) {
    const uint64_t address = reinterpret_cast<uint64_t>(start);
    const bool good = start != nullptr && length != 0 && length <= UINT64_MAX - address;
    next_free = good ? address : 0;
    region_end = good ? address + length : 0;
    pool_size = good ? length : 0;
    return good;
}

bool early_allocator_init() {
    for (const size_t frames : EARLY_POOL_FRAMES) {
        uint64_t phys = 0;
        if (pmm_alloc_contiguous(frames, phys)) {
            return early_allocator_init_pool(phys_to_virt(phys), frames * FRAME_SIZE);
        }
    }
    early_allocator_init_pool(nullptr, 0);
    return false;
}

void* early_allocate(size_t size, size_t alignment) {
    if (size == 0 || alignment == 0 || (alignment & (alignment - 1)) != 0) {
        return nullptr;
    }
    uint64_t start = 0;
    // Written as a subtraction so a huge size cannot wrap around.
    if (next_free == 0 || !align_up(next_free, alignment, start) ||
        start > region_end || size > region_end - start) {
        return nullptr;
    }
    next_free = start + size;
    return reinterpret_cast<void*>(start);
}

uint64_t early_allocator_free_bytes() { return region_end - next_free; }

uint64_t early_allocator_total_bytes() { return pool_size; }

} // namespace chicken::memory
