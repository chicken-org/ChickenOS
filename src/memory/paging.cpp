/**
 * @file    src/memory/paging.cpp
 * @brief   Connects the page-table helpers to kernel memory.
 * @usage   Table frames come from the PMM and are reached through the HHDM.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/hhdm.h>
#include <chicken/memory/paging.h>
#include <chicken/memory/pmm.h>

namespace chicken::memory {

namespace {

/* --- Private Helpers --- */

bool allocate(void*, uint64_t& out_phys) { return pmm_alloc_zeroed_frame(out_phys); }

void release(void*, uint64_t phys) { pmm_free_frame(phys); }

void* reach(void*, uint64_t phys) { return phys_to_virt(phys); }

// Harmless when the changed tables are not the loaded ones.
void invalidate(void*, uint64_t virt) {
    asm volatile("invlpg (%0)" : : "r"(virt) : "memory");
}

/* --- Internal Constants --- */

constexpr PageTableOps KERNEL_OPS{nullptr, allocate, release, reach, invalidate};

} // namespace

/* --- Public API --- */

const PageTableOps& kernel_page_table_ops() { return KERNEL_OPS; }

} // namespace chicken::memory
