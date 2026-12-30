/**
 * @file    src/memory/early_allocator.cpp
 * @brief   Linear allocation from one usable region, through the HHDM.
 * @usage   Initialised after the memory map is sanitized.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/memory/early_allocator.h>
#include <chicken/memory/hhdm.h>
#include <chicken/memory/memory_map.h>

namespace chicken::memory {

namespace {

/* --- Internal Constants --- */

constexpr uint64_t PAGE_SIZE = 4096;

uint64_t next_free = 0; // virtual
uint64_t region_end = 0;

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

bool early_allocator_init() {
    uint64_t best_base = 0;
    uint64_t best_length = 0;
    for (size_t i = 0; i < memory_map_count(); ++i) {
        const Region& region = memory_map_region(i);
        if (region.type != RegionType::Usable) {
            continue;
        }
        const uint64_t end = region.base + region.length; // cannot wrap: sanitized
        uint64_t base = 0;
        // Physical page 0 is never handed out.
        if (!align_up(region.base < PAGE_SIZE ? PAGE_SIZE : region.base, PAGE_SIZE, base) ||
            base >= end) {
            continue;
        }
        if (end - base > best_length) {
            best_base = base;
            best_length = end - base;
        }
    }

    next_free = 0;
    region_end = 0;
    const uint64_t start = reinterpret_cast<uint64_t>(phys_to_virt(best_base));
    if (best_length == 0 || start == 0 || best_length > UINT64_MAX - start) {
        return false;
    }
    next_free = start;
    region_end = start + best_length;
    return true;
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

} // namespace chicken::memory
