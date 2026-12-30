/**
 * @file    include/chicken/memory/memory_map.h
 * @brief   Kernel copy of the physical memory map.
 * @usage   Filled by the Multiboot2 parser; read by the allocator and shell.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#ifndef CHICKEN_MEMORY_MEMORY_MAP_H
#define CHICKEN_MEMORY_MEMORY_MAP_H

#include <stddef.h>
#include <stdint.h>

namespace chicken::memory {

/** @brief Multiboot2 region type for free RAM. */
constexpr uint32_t REGION_USABLE = 1;

/** @brief One physical address range. */
struct Region {
    uint64_t base;   /**< First byte. */
    uint64_t length; /**< Size in bytes. */
    uint32_t type;   /**< Multiboot2 type code. */
};

/** @brief Record a region; extras beyond capacity are dropped. @param region Range. */
void memory_map_add(const Region& region);
/** @brief @return Number of recorded regions. */
size_t memory_map_count();
/** @brief Get a region. @param index Below memory_map_count(). @return Region. */
const Region& memory_map_region(size_t index);
/** @brief @return Total bytes of usable RAM. */
uint64_t memory_map_usable_bytes();
/** @brief Name a type code. @param type Code. @return Static string. */
const char* memory_map_type_name(uint32_t type);

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_MEMORY_MAP_H */
