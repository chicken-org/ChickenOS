/**
 * @file    include/chicken/memory/sanitizer.h
 * @brief   Turns a raw memory map into a sorted, non-overlapping one.
 * @usage   Pure logic; memory_map_sanitize() applies it to the kernel table.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_MEMORY_SANITIZER_H
#define CHICKEN_MEMORY_SANITIZER_H

#include <chicken/memory/memory_map.h>

namespace chicken::memory {

/**
 * @brief Build a page-granular map where the most restrictive type wins.
 *
 * Usable and bootloader-reclaimable ranges shrink to whole pages; every other
 * type grows to cover each page it touches. Touching output of one type is
 * merged. Uses static scratch space, so it is not reentrant.
 *
 * @param in       Raw regions in any order. May be the same array as out.
 * @param in_count Entries in in; those past MEMORY_MAP_CAPACITY are dropped.
 * @param out      Receives regions sorted by base.
 * @param out_cap  Capacity of out; further regions are only counted as dropped.
 * @param stats    Receives what happened.
 * @return Number of regions written to out.
 */
size_t sanitize_regions(const Region* in, size_t in_count, Region* out,
                        size_t out_cap, SanitizeStats& stats);

/**
 * @brief Check the invariant sanitize_regions() establishes.
 * @return true if regions are non-empty, sorted, disjoint and page-aligned
 *         (only a region clamped at the top of memory may end mid-page).
 */
bool regions_are_sanitized(const Region* regions, size_t count);

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_SANITIZER_H */
