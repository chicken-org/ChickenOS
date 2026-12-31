/**
 * @file    include/chicken/memory/pmm.h
 * @brief   The kernel's physical memory manager.
 * @usage   kernel_main calls pmm_init() right after the map is sanitized.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 *
 * Single core and not for interrupt handlers until spinlocks arrive in v0.3.0.
 */
#ifndef CHICKEN_MEMORY_PMM_H
#define CHICKEN_MEMORY_PMM_H

#include <chicken/memory/frame_allocator.h>
#include <chicken/memory/reclaim.h>

namespace chicken::memory {

/**
 * @brief Place the bitmap and build it from the sanitized map. Needs the HHDM.
 * Calling it again forgets every allocation.
 * @return false if no usable region can hold the bitmap.
 */
bool pmm_init();
/** @brief @return true after a successful pmm_init(). */
bool pmm_ready();

/** @brief See FrameAllocator::alloc_frame. */
bool pmm_alloc_frame(uint64_t& out_phys);
/** @brief Allocate one frame and clear it through the HHDM. */
bool pmm_alloc_zeroed_frame(uint64_t& out_phys);
/** @brief See FrameAllocator::free_frame. */
bool pmm_free_frame(uint64_t phys);
/** @brief See FrameAllocator::alloc_contiguous. */
bool pmm_alloc_contiguous(size_t count, uint64_t& out_phys);
/** @brief See FrameAllocator::free_contiguous. */
bool pmm_free_contiguous(uint64_t phys, size_t count);
/** @brief See FrameAllocator::reserve_range. */
void pmm_reserve_range(uint64_t base, uint64_t length);
/** @brief See FrameAllocator::release_range. */
void pmm_release_range(uint64_t base, uint64_t length);
/**
 * @brief Turn bootloader reclaimable memory into usable, free frames, in both
 * the memory map and the bitmap. Calling it again frees nothing more.
 * @param needed Ranges still in use; their regions are kept. @param count Entries.
 * @return What this call did; zero before pmm_init().
 */
ReclaimStats pmm_reclaim_bootloader(const PhysRange* needed, size_t count);
/** @brief @return Bytes reclaimed since pmm_init(). */
uint64_t pmm_reclaimed_bytes();
/** @brief @return true once pmm_reclaim_bootloader() has run. */
bool pmm_reclaim_ran();
/** @brief @return Regions the last reclaim had to keep. */
size_t pmm_reclaim_kept_regions();
/** @brief See FrameAllocator::is_allocated. */
bool pmm_is_allocated(uint64_t phys);
/** @brief @return Current counters; all zero before pmm_init(). */
FrameStats pmm_stats();

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_PMM_H */
