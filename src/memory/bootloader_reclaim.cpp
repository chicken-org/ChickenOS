/**
 * @file    src/memory/bootloader_reclaim.cpp
 * @brief   Finds what the CPU and kernel still use before loader memory is freed.
 * @usage   Privileged reads; the decision itself is in reclaim.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/bootloader_reclaim.h>
#include <chicken/memory/paging.h>
#include <chicken/memory/pmm.h>

extern "C" char kernel_stack_bottom[], kernel_stack_top[];

namespace chicken::memory {

namespace {

/* --- Internal Constants --- */

/** Revision 0 is 20 bytes, later ones 36; take the larger. */
constexpr uint64_t RSDP_SIZE = 36;
constexpr size_t NEEDED_CAPACITY = 24;

struct __attribute__((packed)) DescriptorPointer {
    uint16_t limit;
    uint64_t base;
};

/** The physical ranges that must survive. */
struct Needed {
    PhysRange ranges[NEEDED_CAPACITY];
    size_t count = 0;
    bool complete = true;

    void add(uint64_t base, uint64_t length) {
        if (count == NEEDED_CAPACITY) {
            complete = false;
            return;
        }
        ranges[count++] = {base, length};
    }

    // Page by page through the live tables, so it holds for any mapping.
    void add_virtual(uint64_t virt, uint64_t length, uint64_t pml4) {
        const uint64_t last = virt + length - 1;
        for (uint64_t page = virt - virt % FRAME_SIZE; page <= last;
             page += FRAME_SIZE) {
            Translation found{};
            if (translate(kernel_page_table_ops(), pml4, page, found) !=
                PageResult::Ok) {
                complete = false;
                return;
            }
            add(found.phys, FRAME_SIZE);
        }
    }
};

} // namespace

/* --- Public API --- */

bool reclaim_bootloader_memory(const kernel::BootInfo& info, ReclaimStats& stats) {
    stats = {};
    uint64_t cr3 = 0;
    uint64_t rsp = 0;
    DescriptorPointer gdt{};
    DescriptorPointer idt{};
    asm volatile("mov %%cr3, %0" : "=r"(cr3));
    asm volatile("mov %%rsp, %0" : "=r"(rsp));
    asm volatile("sgdt %0" : "=m"(gdt));
    asm volatile("sidt %0" : "=m"(idt));
    const uint64_t pml4 = cr3 & PAGE_ADDR_MASK;

    Needed needed;
    // Only the root: the lower tables came from the PMM, so from Usable memory.
    needed.add(pml4, FRAME_SIZE);
    needed.add_virtual(gdt.base, gdt.limit + 1u, pml4);
    needed.add_virtual(idt.base, idt.limit + 1u, pml4);
    needed.add_virtual(rsp, 1, pml4);
    needed.add_virtual(
        reinterpret_cast<uint64_t>(kernel_stack_bottom),
        static_cast<uint64_t>(kernel_stack_top - kernel_stack_bottom), pml4);
    const uint64_t rsdp = info.rsdp_address;
    if (rsdp != 0) {
        // Arithmetic, not a table walk: the RSDP may sit in unmapped memory.
        needed.add(rsdp >= info.hhdm_offset ? rsdp - info.hhdm_offset : rsdp,
                   RSDP_SIZE);
    }
    if (!needed.complete) {
        return false;
    }
    stats = pmm_reclaim_bootloader(needed.ranges, needed.count);
    return true;
}

} // namespace chicken::memory
