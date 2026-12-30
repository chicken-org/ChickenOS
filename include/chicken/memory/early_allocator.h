/**
 * @file    include/chicken/memory/early_allocator.h
 * @brief   Bump allocator used before the v0.2 heap exists.
 * @usage   Backs operator new; blocks are never freed.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#ifndef CHICKEN_MEMORY_EARLY_ALLOCATOR_H
#define CHICKEN_MEMORY_EARLY_ALLOCATOR_H

#include <stddef.h>
#include <stdint.h>

namespace chicken::memory {

/**
 * @brief Claim the largest usable region above physical page 0.
 * The memory map and HHDM offset must already be set.
 * @return false if there is no usable memory.
 */
bool early_allocator_init();
/** @brief Allocate. @param size Bytes, non-zero. @param alignment Power of two. @return HHDM pointer or nullptr. */
void* early_allocate(size_t size, size_t alignment);
/** @brief @return Bytes still available. */
uint64_t early_allocator_free_bytes();

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_EARLY_ALLOCATOR_H */
