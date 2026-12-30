/**
 * @file    include/chicken/memory/early_allocator.h
 * @brief   Bump allocator used before the v0.2 heap exists.
 * @usage   Backs operator new; blocks are never freed.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_MEMORY_EARLY_ALLOCATOR_H
#define CHICKEN_MEMORY_EARLY_ALLOCATOR_H

#include <stddef.h>
#include <stdint.h>

namespace chicken::memory {

/** @brief Pool sizes tried in turn, in frames: 1 MiB, then less for tiny machines. */
constexpr size_t EARLY_POOL_FRAMES[] = {256, 64, 16};

/**
 * @brief Claim a pool from the PMM, so the two can never share memory.
 * pmm_init() must have succeeded.
 * @return false if no pool size could be allocated.
 */
bool early_allocator_init();
/** @brief Hand the allocator a mapped block. @param start First byte. @param length Bytes. @return false if null, empty or wrapping. */
bool early_allocator_init_pool(void* start, uint64_t length);
/** @brief Allocate. @param size Bytes, non-zero. @param alignment Power of two. @return HHDM pointer or nullptr. */
void* early_allocate(size_t size, size_t alignment);
/** @brief @return Bytes still available. */
uint64_t early_allocator_free_bytes();
/** @brief @return Size of the pool. */
uint64_t early_allocator_total_bytes();

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_EARLY_ALLOCATOR_H */
