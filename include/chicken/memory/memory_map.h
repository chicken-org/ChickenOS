/**
 * @file    include/chicken/memory/memory_map.h
 * @brief   Kernel copy of the physical memory map.
 * @usage   Filled by the boot adapter; read by the allocator and shell.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_MEMORY_MEMORY_MAP_H
#define CHICKEN_MEMORY_MEMORY_MAP_H

#include <stddef.h>
#include <stdint.h>

namespace chicken::memory {

/** @brief Number of regions the table can hold. */
constexpr size_t MEMORY_MAP_CAPACITY = 256;

/** @brief Kernel-side classification of a region. */
enum class RegionType : uint32_t {
    Usable, Reserved, AcpiReclaimable, AcpiNvs, BadMemory,
    BootloaderReclaimable, ExecutableAndModules, Framebuffer, ReservedMapped
};

/** @brief One physical address range. */
struct Region {
    uint64_t base;   /**< First byte. */
    uint64_t length; /**< Size in bytes. */
    RegionType type; /**< Classification. */
};

/** @brief What the last sanitizer pass did. */
struct SanitizeStats {
    size_t raw_count;         /**< Regions given to it. */
    size_t final_count;       /**< Regions it produced. */
    size_t merged_count;      /**< Joins of touching same-type inputs. */
    size_t overlaps_resolved; /**< Address intervals claimed more than once. */
    size_t dropped_count;     /**< Regions lost to table capacity. */
};

/** @brief Empty the table, the dropped counter and the stats. */
void memory_map_reset();
/** @brief Record a region, clamping one that would wrap. @param region Range. @return false if empty or the table is full. */
bool memory_map_add(const Region& region);
/** @brief Sort, page-align, de-overlap and merge the table in place. */
void memory_map_sanitize();
/** @brief @return true if the table satisfies regions_are_sanitized(). */
bool memory_map_is_sanitized();
/** @brief @return Stats of the last memory_map_sanitize(); zero before it. */
const SanitizeStats& memory_map_sanitize_stats();
/** @brief @return Number of recorded regions. */
size_t memory_map_count();
/** @brief @return Regions lost because the table was full. */
size_t memory_map_dropped();
/** @brief Get a region. @param index Below memory_map_count(). @return Region. */
const Region& memory_map_region(size_t index);
/** @brief @return The regions as an array of memory_map_count() entries. */
const Region* memory_map_data();
/** @brief @return Total bytes of usable RAM, saturating. */
uint64_t memory_map_usable_bytes();
/** @brief Byte totals by broad class; each saturates. */
struct MemorySummary {
    uint64_t usable;      /**< Free RAM. */
    uint64_t reclaimable; /**< Bootloader reclaimable. */
    uint64_t other;       /**< Every other region. */
};

/** @brief @return Totals over the recorded regions. */
MemorySummary memory_map_summary();
/** @brief Name a type. @param type Classification. @return Static string. */
const char* memory_map_type_name(RegionType type);

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_MEMORY_MAP_H */
