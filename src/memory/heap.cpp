/**
 * @file    src/memory/heap.cpp
 * @brief   Gives the heap real memory and panics on misuse.
 * @usage   The logic is in heap_core.cpp and heap_window.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/kernel/panic.h>
#include <chicken/memory/heap.h>
#include <chicken/memory/kernel_map.h>
#include <chicken/memory/paging.h>
#include <chicken/memory/pmm.h>

namespace chicken::memory {

namespace {

/* --- Internal Constants --- */

Heap heap;
HeapWindow window;

/* --- Private Helpers --- */

bool alloc_frame(void*, uint64_t& out_phys) { return pmm_alloc_frame(out_phys); }

void free_frame(void*, uint64_t phys) { pmm_free_frame(phys); }

const char* message(HeapError error) {
    switch (error) {
        case HeapError::Ok: break;
        case HeapError::OutsideHeap: return "kfree: pointer outside the heap";
        case HeapError::NotAllocation: return "kfree: not a heap allocation";
        case HeapError::DoubleFree: return "kfree: double free";
        case HeapError::CorruptHeader: return "heap: corrupted block header";
        case HeapError::Overrun: return "kfree: buffer overrun";
    }
    return "heap: unknown error";
}

/** Highest physical address the direct map reaches. */
uint64_t direct_map_top(const kernel::BootInfo& info) {
    uint64_t top = 0;
    for (size_t i = 0; i < memory_map_count(); ++i) {
        const Region& r = memory_map_data()[i];
        if (is_direct_mapped(r.type) && r.base + r.length > top) {
            top = r.base + r.length;
        }
    }
    if (info.has_framebuffer) {
        // The plan maps the framebuffer whether or not the memory map lists it.
        const uint64_t end = info.framebuffer.address - info.hhdm_offset +
                             info.framebuffer.pitch * info.framebuffer.height;
        top = end > top ? end : top;
    }
    return top;
}

} // namespace

/* --- Public API --- */

const char* heap_init(const kernel::BootInfo& info) {
    if (!heap_window_is_clear(info.hhdm_offset, direct_map_top(info),
                              info.kernel_virt_base)) {
        return "heap: window overlaps the direct map or the kernel";
    }
    uint64_t cr3 = 0;
    asm volatile("mov %%cr3, %0" : "=r"(cr3));
    const HeapWindowSource source{&kernel_page_table_ops(), cr3 & PAGE_ADDR_MASK,
                                  alloc_frame, free_frame, nullptr};
    if (!window.init(source)) {
        return "heap: cannot claim its page table entry";
    }
    if (!heap.init(HEAP_WINDOW_BASE, HEAP_WINDOW_SIZE, window.backing())) {
        return "heap: bad window";
    }
    return nullptr;
}

void* kmalloc(size_t size) { return kmalloc_aligned(size, HEAP_ALIGNMENT); }

void* kmalloc_aligned(size_t size, size_t alignment) {
    HeapError error = HeapError::Ok;
    void* block = heap.allocate(size, alignment, error);
    if (error != HeapError::Ok) {
        kernel::panic_message(message(error));
    }
    return block;
}

void kfree(void* pointer) {
    const HeapError error = heap.free(pointer);
    if (error != HeapError::Ok) {
        kernel::panic_message(message(error));
    }
}

bool heap_check(HeapStats& stats) { return heap.check(stats) == HeapError::Ok; }

size_t heap_frames_held() { return window.frames_held(); }

} // namespace chicken::memory
