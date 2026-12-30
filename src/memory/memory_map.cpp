/**
 * @file    src/memory/memory_map.cpp
 * @brief   Fixed-capacity, overflow-safe memory region table.
 * @usage   Needs no allocator, so it works first at boot.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/memory/memory_map.h>

namespace chicken::memory {

namespace {

/* --- Internal Constants --- */

Region regions[MEMORY_MAP_CAPACITY];
size_t region_count = 0;
size_t dropped_count = 0;

} // namespace

/* --- Public API --- */

void memory_map_reset() {
    region_count = 0;
    dropped_count = 0;
}

bool memory_map_add(const Region& region) {
    Region clean = region;
    // Keep base + length representable so later arithmetic cannot wrap.
    if (clean.length > UINT64_MAX - clean.base) {
        clean.length = UINT64_MAX - clean.base;
    }
    if (clean.length == 0) {
        return false;
    }
    if (region_count == MEMORY_MAP_CAPACITY) {
        ++dropped_count;
        return false;
    }
    regions[region_count++] = clean;
    return true;
}

void memory_map_sort() {
    // Insertion sort: tiny table, usually already ordered.
    for (size_t i = 1; i < region_count; ++i) {
        const Region current = regions[i];
        size_t j = i;
        for (; j > 0 && regions[j - 1].base > current.base; --j) {
            regions[j] = regions[j - 1];
        }
        regions[j] = current;
    }
}

size_t memory_map_count() { return region_count; }

size_t memory_map_dropped() { return dropped_count; }

const Region& memory_map_region(size_t index) { return regions[index]; }

MemorySummary memory_map_summary() {
    MemorySummary summary{};
    for (size_t i = 0; i < region_count; ++i) {
        uint64_t& total = regions[i].type == RegionType::Usable ? summary.usable
                          : regions[i].type == RegionType::BootloaderReclaimable
                              ? summary.reclaimable
                              : summary.other;
        const uint64_t length = regions[i].length;
        total = length > UINT64_MAX - total ? UINT64_MAX : total + length;
    }
    return summary;
}

uint64_t memory_map_usable_bytes() { return memory_map_summary().usable; }

const char* memory_map_type_name(RegionType type) {
    switch (type) {
        case RegionType::Usable: return "Usable";
        case RegionType::Reserved: return "Reserved";
        case RegionType::AcpiReclaimable: return "ACPI Reclaimable";
        case RegionType::AcpiNvs: return "ACPI NVS";
        case RegionType::BadMemory: return "Bad Memory";
        case RegionType::BootloaderReclaimable: return "Bootloader Reclaimable";
        case RegionType::ExecutableAndModules: return "Executable & Modules";
        case RegionType::Framebuffer: return "Framebuffer";
        case RegionType::ReservedMapped: return "Reserved (Mapped)";
    }
    return "Unknown";
}

} // namespace chicken::memory
