/**
 * @file    src/memory/early_allocator.cpp
 * @brief   Linear allocation from one usable region.
 * @usage   Initialised after the memory map is parsed.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/memory/early_allocator.h>
#include <chicken/memory/memory_map.h>

namespace chicken::memory {

namespace {

/* --- Internal Constants --- */

constexpr uint64_t IDENTITY_LIMIT = 0x100000000ULL; // only 0-4 GiB is mapped
constexpr uint64_t PAGE_SIZE = 4096;

uint64_t next_free = 0;
uint64_t region_end = 0;

/* --- Private Helpers --- */

uint64_t align_up(uint64_t value, uint64_t alignment) {
    return (value + alignment - 1) & ~(alignment - 1);
}

} // namespace

/* --- Public API --- */

bool early_allocator_init(uint64_t first_free) {
    const uint64_t start = align_up(first_free, PAGE_SIZE);
    for (size_t i = 0; i < memory_map_count(); ++i) {
        const Region& region = memory_map_region(i);
        uint64_t end = region.base + region.length;
        end = end > IDENTITY_LIMIT ? IDENTITY_LIMIT : end;
        if (region.type == REGION_USABLE && region.base <= start && start < end) {
            next_free = start;
            region_end = end;
            return true;
        }
    }
    return false;
}

void* early_allocate(size_t size, size_t alignment) {
    if (size == 0 || alignment == 0 || (alignment & (alignment - 1)) != 0) {
        return nullptr;
    }
    const uint64_t start = align_up(next_free, alignment);
    // Written as a subtraction so a huge size cannot wrap around.
    if (next_free == 0 || start > region_end || size > region_end - start) {
        return nullptr;
    }
    next_free = start + size;
    return reinterpret_cast<void*>(start);
}

uint64_t early_allocator_free_bytes() { return region_end - next_free; }

} // namespace chicken::memory
