/**
 * @file    include/chicken/memory/reclaim.h
 * @brief   Chooses which bootloader reclaimable memory may become usable.
 * @usage   Pure logic over a region array; pmm.cpp applies the result.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_MEMORY_RECLAIM_H
#define CHICKEN_MEMORY_RECLAIM_H

#include <chicken/memory/memory_map.h>

namespace chicken::memory {

/** @brief A run of physical addresses. */
struct PhysRange {
    uint64_t base;   /**< First byte. */
    uint64_t length; /**< Size in bytes. */
};

/** @brief What one reclaim pass decided. */
struct ReclaimStats {
    uint64_t bytes;      /**< Turned from reclaimable into usable. */
    size_t kept_regions; /**< Left alone because something needed lies in them. */
};

/**
 * @brief Retype the whole pages of each bootloader reclaimable region, at or
 * above 1 MiB, as Usable.
 *
 * A region whose pages hold any byte of a needed range is left as it is. Memory
 * below 1 MiB and partial pages stay reclaimable. Touching regions of one type
 * are merged. A second pass over the result releases nothing.
 *
 * @param in       Sorted, disjoint regions. Must not overlap out.
 * @param count    Entries in in; at most capacity and MEMORY_MAP_CAPACITY.
 * @param needed   Ranges still in use. @param needed_count Entries.
 * @param out      Receives the new map. @param capacity Its size. A region that
 *                 would have to be split with no room left is kept.
 * @param released Receives the ranges to free; room for count entries.
 * @param released_count Receives how many.
 * @param stats    Receives the totals.
 * @return Regions written to out.
 */
size_t plan_reclaim(const Region* in, size_t count, const PhysRange* needed,
                    size_t needed_count, Region* out, size_t capacity,
                    PhysRange* released, size_t& released_count,
                    ReclaimStats& stats);

/**
 * @brief Apply plan_reclaim() to the kernel's memory map.
 * @param released Room for MEMORY_MAP_CAPACITY ranges.
 */
ReclaimStats memory_map_reclaim(const PhysRange* needed, size_t needed_count,
                                PhysRange* released, size_t& released_count);

/** @brief @return Bytes plan_reclaim() would release with nothing needed. */
uint64_t reclaimable_bytes(const Region* regions, size_t count);

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_RECLAIM_H */
