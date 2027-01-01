/**
 * @file    include/chicken/memory/heap.h
 * @brief   The kernel heap: kmalloc and kfree.
 * @usage   heap_init() once, after the PMM and our page tables.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 *
 * NOT LOCKED: never call these from an interrupt or exception handler. Locking
 * arrives with v0.3.0.
 */
#ifndef CHICKEN_MEMORY_HEAP_H
#define CHICKEN_MEMORY_HEAP_H

#include <chicken/kernel/boot_info.h>
#include <chicken/memory/heap_window.h>

namespace chicken::memory {

/** @brief Set up the window. @return nullptr, or why it could not be done. */
const char* heap_init(const kernel::BootInfo& info);

/** @brief @return 16-byte aligned memory, or nullptr for 0 bytes or none left. */
void* kmalloc(size_t size);
/**
 * @brief kmalloc() at a multiple of alignment.
 * @return nullptr also if alignment is not a power of two.
 */
void* kmalloc_aligned(size_t size, size_t alignment);
/** @brief Release a block; null is ignored. Misuse panics. */
void kfree(void* pointer);

/** @brief Walk the whole heap. @param stats Filled. @return true if consistent. */
bool heap_check(HeapStats& stats);
/** @brief @return Frames the heap holds, page tables included. */
size_t heap_frames_held();

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_HEAP_H */
