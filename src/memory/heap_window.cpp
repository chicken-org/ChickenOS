/**
 * @file    src/memory/heap_window.cpp
 * @brief   Maps and unmaps heap pages one frame at a time.
 * @usage   No globals or privileged instructions; exercised by host tests.
 *
 * Copyright (c) 2026 Muhammad Nouraei.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/heap_window.h>

namespace chicken::memory {

/* --- Public API --- */

bool heap_window_is_clear(uint64_t hhdm_offset, uint64_t mapped_top,
                          uint64_t image_base) {
    constexpr uint64_t low = HEAP_WINDOW_BASE - PAGE_SIZE;
    constexpr uint64_t high =
        HEAP_WINDOW_BASE + Heap::footprint(HEAP_WINDOW_SIZE) + PAGE_SIZE;
    // Written as differences so that no sum can wrap.
    const bool clear_of_direct_map =
        hhdm_offset >= high ||
        (hhdm_offset <= low && mapped_top <= low - hhdm_offset);
    return clear_of_direct_map && image_base >= high;
}

bool HeapWindow::init(const HeapWindowSource& source) {
    if (source.ops == nullptr || source.ops->alloc_table == nullptr ||
        source.ops->free_table == nullptr || source.ops->phys_to_virt == nullptr ||
        source.alloc_frame == nullptr || source.free_frame == nullptr) {
        return false;
    }
    m_source = source;
    m_ops = {this, alloc_table, free_table, reach, flush};
    m_pages = m_tables = 0;
    return create_top_entry(m_ops, source.pml4_phys, HEAP_WINDOW_BASE) ==
           PageResult::Ok;
}

HeapBacking HeapWindow::backing() { return {this, map, unmap}; }

bool HeapWindow::map(void* context, uint64_t virt) {
    auto& self = *static_cast<HeapWindow*>(context);
    uint64_t phys = 0;
    if (!self.m_source.alloc_frame(self.m_source.context, phys)) {
        return false;
    }
    // map_page() frees any table it made if it cannot finish.
    if (map_page(self.m_ops, self.m_source.pml4_phys, virt, phys,
                 PAGE_WRITABLE | PAGE_NO_EXECUTE) != PageResult::Ok) {
        self.m_source.free_frame(self.m_source.context, phys);
        return false;
    }
    ++self.m_pages;
    return true;
}

void HeapWindow::unmap(void* context, uint64_t virt) {
    auto& self = *static_cast<HeapWindow*>(context);
    uint64_t phys = 0;
    if (unmap_page(self.m_ops, self.m_source.pml4_phys, virt, phys, true,
                   true) == PageResult::Ok) {
        self.m_source.free_frame(self.m_source.context, phys);
        --self.m_pages;
    }
}

bool HeapWindow::alloc_table(void* context, uint64_t& out_phys) {
    auto& self = *static_cast<HeapWindow*>(context);
    const PageTableOps& ops = *self.m_source.ops;
    if (!ops.alloc_table(ops.context, out_phys)) {
        return false;
    }
    ++self.m_tables;
    return true;
}

void HeapWindow::free_table(void* context, uint64_t phys) {
    auto& self = *static_cast<HeapWindow*>(context);
    const PageTableOps& ops = *self.m_source.ops;
    ops.free_table(ops.context, phys);
    --self.m_tables;
}

void* HeapWindow::reach(void* context, uint64_t phys) {
    const PageTableOps& ops = *static_cast<HeapWindow*>(context)->m_source.ops;
    return ops.phys_to_virt(ops.context, phys);
}

void HeapWindow::flush(void* context, uint64_t virt) {
    const PageTableOps& ops = *static_cast<HeapWindow*>(context)->m_source.ops;
    if (ops.flush != nullptr) {
        ops.flush(ops.context, virt);
    }
}

} // namespace chicken::memory
