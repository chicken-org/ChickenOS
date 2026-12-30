/**
 * @file    tests/test_memory.cpp
 * @brief   Tests for the memory map and early allocator.
 * @usage   Fakes the HHDM by pointing its offset at a host buffer.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/early_allocator.h>
#include <chicken/memory/hhdm.h>
#include <chicken/memory/memory_map.h>

#include "test.h"

using namespace chicken::memory;

void test_memory_management() {
    memory_map_reset();
    CHECK(!memory_map_add({0x1000, 0, RegionType::Usable}));
    CHECK(memory_map_add({UINT64_MAX - 10, 100, RegionType::Reserved}));
    CHECK(memory_map_region(0).length == 10); // clamped, cannot wrap
    CHECK(memory_map_add({0x1000, 0x2000, RegionType::Usable}));
    CHECK(!memory_map_is_sanitized()); // out of order until sanitized
    CHECK(memory_map_usable_bytes() == 0x2000);

    memory_map_reset();
    for (size_t i = 0; i < MEMORY_MAP_CAPACITY + 3; ++i) {
        memory_map_add({i * 0x1000, 0x1000, RegionType::Usable});
    }
    CHECK(memory_map_count() == MEMORY_MAP_CAPACITY);
    CHECK(memory_map_dropped() == 3);

    memory_map_reset();
    memory_map_add({0, UINT64_MAX, RegionType::Usable});
    memory_map_add({0, UINT64_MAX, RegionType::Usable});
    CHECK(memory_map_usable_bytes() == UINT64_MAX); // saturates

    // "Physical" 0x10000 upward maps onto this buffer.
    alignas(4096) static unsigned char ram[4 * 4096];
    set_hhdm_offset(reinterpret_cast<uint64_t>(ram) - 0x10000);
    CHECK(!early_allocator_init_pool(nullptr, 4096));
    CHECK(!early_allocator_init_pool(ram, 0));
    CHECK(!early_allocator_init_pool(ram, UINT64_MAX)); // would wrap
    CHECK(early_allocate(16, 16) == nullptr);
    CHECK(early_allocator_free_bytes() == 0 && early_allocator_total_bytes() == 0);

    CHECK(early_allocator_init_pool(ram, sizeof(ram)));
    CHECK(early_allocator_free_bytes() == sizeof(ram));
    CHECK(early_allocator_total_bytes() == sizeof(ram));

    void* first = early_allocate(1, 1);
    CHECK(first == ram);
    void* aligned = early_allocate(64, 256);
    CHECK(aligned == ram + 256);
    CHECK(virt_to_phys(aligned) == 0x10100);
    CHECK(early_allocate(0, 8) == nullptr);
    CHECK(early_allocate(8, 0) == nullptr);
    CHECK(early_allocate(8, 3) == nullptr);
    CHECK(early_allocate(SIZE_MAX, 8) == nullptr);
    CHECK(early_allocate(8, 1ULL << 63) == nullptr);
    const uint64_t left = early_allocator_free_bytes();
    CHECK(early_allocate(left + 1, 1) == nullptr);
    CHECK(early_allocate(left, 1) != nullptr);
    CHECK(early_allocator_free_bytes() == 0);

    memory_map_reset();
}
