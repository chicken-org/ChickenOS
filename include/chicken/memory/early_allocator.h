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
 * @brief Claim the usable region that follows the given address.
 * @param first_free Lowest address not used by the kernel or boot data.
 * @return false if no usable memory is found.
 */
bool early_allocator_init(uint64_t first_free);
/** @brief Allocate. @param size Bytes. @param alignment Power of two. @return Block or nullptr. */
void* early_allocate(size_t size, size_t alignment);
/** @brief @return Bytes still available. */
uint64_t early_allocator_free_bytes();

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_EARLY_ALLOCATOR_H */
