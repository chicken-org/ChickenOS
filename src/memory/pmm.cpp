/**
 * @file    src/memory/pmm.cpp
 * @brief   Connects the frame allocator to the memory map and the HHDM.
 * @usage   The only owner of the system frame bitmap.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/lib/string.h>
#include <chicken/memory/hhdm.h>
#include <chicken/memory/pmm.h>

namespace chicken::memory {

namespace {

/* --- Internal Constants --- */

FrameAllocator frames;
bool ready = false;

} // namespace

/* --- Public API --- */

bool pmm_init() {
    ready = false;
    frames = FrameAllocator{};
    const Region* regions = memory_map_data();
    const size_t count = memory_map_count();
    const uint64_t total = frames_to_track(regions, count);
    uint64_t bitmap_phys = 0;
    if (total == 0 ||
        !find_bitmap_home(regions, count, bitmap_storage_for(total), bitmap_phys)) {
        return false;
    }
    frames.init(static_cast<uint8_t*>(phys_to_virt(bitmap_phys)), total, bitmap_phys,
                regions, count);
    ready = true;
    return true;
}

bool pmm_ready() { return ready; }

bool pmm_alloc_frame(uint64_t& out_phys) { return frames.alloc_frame(out_phys); }

bool pmm_alloc_zeroed_frame(uint64_t& out_phys) {
    if (!frames.alloc_frame(out_phys)) {
        return false;
    }
    memset(phys_to_virt(out_phys), 0, FRAME_SIZE);
    return true;
}

bool pmm_free_frame(uint64_t phys) { return frames.free_frame(phys); }

bool pmm_alloc_contiguous(size_t count, uint64_t& out_phys) {
    return frames.alloc_contiguous(count, out_phys);
}

bool pmm_free_contiguous(uint64_t phys, size_t count) {
    return frames.free_contiguous(phys, count);
}

void pmm_reserve_range(uint64_t base, uint64_t length) {
    frames.reserve_range(base, length);
}

void pmm_release_range(uint64_t base, uint64_t length) {
    frames.release_range(base, length);
}

bool pmm_is_allocated(uint64_t phys) { return frames.is_allocated(phys); }

FrameStats pmm_stats() { return frames.stats(); }

} // namespace chicken::memory
