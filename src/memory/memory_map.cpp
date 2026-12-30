/**
 * @file    src/memory/memory_map.cpp
 * @brief   Fixed-capacity memory region table.
 * @usage   Needs no allocator, so it works first at boot.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/memory/memory_map.h>

namespace chicken::memory {

namespace {

/* --- Internal Constants --- */

constexpr size_t MAX_REGIONS = 64;
Region regions[MAX_REGIONS];
size_t region_count = 0;

} // namespace

/* --- Public API --- */

void memory_map_add(const Region& region) {
    if (region_count < MAX_REGIONS) {
        regions[region_count++] = region;
    }
}

size_t memory_map_count() { return region_count; }

const Region& memory_map_region(size_t index) { return regions[index]; }

uint64_t memory_map_usable_bytes() {
    uint64_t total = 0;
    for (size_t i = 0; i < region_count; ++i) {
        if (regions[i].type == REGION_USABLE) {
            total += regions[i].length;
        }
    }
    return total;
}

const char* memory_map_type_name(uint32_t type) {
    switch (type) {
        case REGION_USABLE: return "Usable";
        case 3: return "ACPI reclaimable";
        case 4: return "ACPI NVS";
        case 5: return "Bad RAM";
        default: return "Reserved";
    }
}

} // namespace chicken::memory
