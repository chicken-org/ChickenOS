/**
 * @file    include/chicken/memory/heap_window.h
 * @brief   Backs the heap's virtual window with individual frames.
 * @usage   Pure logic over page-table and frame callbacks.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_MEMORY_HEAP_WINDOW_H
#define CHICKEN_MEMORY_HEAP_WINDOW_H

#include <chicken/memory/heap_core.h>
#include <chicken/memory/page_table.h>

namespace chicken::memory {

/* --- Internal Constants --- */

/** @brief PML4 slot 384: far above the direct map, below the kernel image. */
constexpr uint64_t HEAP_WINDOW_BASE = 0xFFFFC00000000000ull;
/** @brief The most the heap may ever map. The pages either side stay unmapped. */
constexpr size_t HEAP_WINDOW_SIZE = 1ull << 30;

/* --- Public API --- */

/** @brief Where page tables and frames come from. */
struct HeapWindowSource {
    const PageTableOps* ops; /**< alloc_table and free_table are required. */
    uint64_t pml4_phys;
    bool (*alloc_frame)(void* context, uint64_t& out_phys);
    void (*free_frame)(void* context, uint64_t phys);
    void* context; /**< For the frame callbacks. */
};

/**
 * @brief Keep clear of the direct map, the image and both guard pages.
 * @param hhdm_offset Direct map base. @param mapped_top Highest physical address
 * it maps, exclusive. @param image_base Lowest address of the kernel image.
 */
bool heap_window_is_clear(uint64_t hhdm_offset, uint64_t mapped_top,
                          uint64_t image_base);

class HeapWindow {
public:
    /**
     * @brief Give the window its PML4 entry and an empty PDPT, which stay for
     * good so that later address spaces can share them.
     * @return false if the entry was in use or no frame was free.
     */
    bool init(const HeapWindowSource& source);
    /** @brief @return Callbacks for Heap::init(). Pages are RW and no-execute. */
    HeapBacking backing();
    /** @brief @return Frames held now: heap pages plus page tables. */
    size_t frames_held() const { return m_pages + m_tables; }

private:
    static bool map(void* context, uint64_t virt);
    static void unmap(void* context, uint64_t virt);
    static bool alloc_table(void* context, uint64_t& out_phys);
    static void free_table(void* context, uint64_t phys);
    static void* reach(void* context, uint64_t phys);
    static void flush(void* context, uint64_t virt);

    HeapWindowSource m_source{};
    PageTableOps m_ops{}; /**< The source's, counting table frames. */
    size_t m_pages = 0;
    size_t m_tables = 0;
};

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_HEAP_WINDOW_H */
