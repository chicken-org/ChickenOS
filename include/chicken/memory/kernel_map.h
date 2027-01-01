/**
 * @file    include/chicken/memory/kernel_map.h
 * @brief   Decides what the kernel address space contains.
 * @usage   Pure logic; kernel_address_space.cpp builds and loads the result.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 *
 * Anything not in the plan stays unmapped, including address 0.
 */
#ifndef CHICKEN_MEMORY_KERNEL_MAP_H
#define CHICKEN_MEMORY_KERNEL_MAP_H

#include <chicken/memory/memory_map.h>
#include <chicken/memory/page_table.h>

namespace chicken::memory {

/* --- Internal Constants --- */

/** @brief Every region, plus the image sections and the splits around them. */
constexpr size_t KERNEL_MAP_CAPACITY = MEMORY_MAP_CAPACITY + 16;

/** @brief Read-write data: direct map, requests, data and bss. */
constexpr uint64_t MAP_DATA = PAGE_WRITABLE | PAGE_NO_EXECUTE;
/** @brief Constants, and the direct map's view of code and constants. */
constexpr uint64_t MAP_RODATA = PAGE_NO_EXECUTE;
/** @brief Code: neither writable nor no-execute. */
constexpr uint64_t MAP_TEXT = 0;
/** @brief PAT entry 5, which Limine programs as write-combining. */
constexpr uint64_t MAP_FRAMEBUFFER = MAP_DATA | PAGE_PAT | PAGE_WRITE_THROUGH;

/* --- Public API --- */

/** @brief Where the linker and the loader put the kernel image. */
struct KernelImage {
    uint64_t virt_base; /**< Virtual address that phys_base is loaded at. */
    uint64_t phys_base;
    uint64_t requests_start, requests_end; /**< Page aligned, like all below. */
    uint64_t text_start, text_end;
    uint64_t rodata_start, rodata_end; /**< Includes init_array. */
    uint64_t data_start, data_end;     /**< Data and bss. */
    uint64_t stack_guard;              /**< A page inside data, left unmapped. */
};

/** @brief One run of pages with the same flags. */
struct Mapping {
    uint64_t virt;
    uint64_t phys;
    uint64_t length;
    uint64_t flags;
};

/** @brief Outcome of planning. */
enum class PlanResult { Ok, BadImage, BadHhdm, BadFramebuffer, BadRegion, TooManyMappings };

/** @brief Input of the planner. */
struct PlanInput {
    const Region* regions; /**< Sanitized memory map. */
    size_t region_count;
    uint64_t hhdm_offset;
    uint64_t framebuffer_virt;  /**< Active mode, inside the direct map. */
    uint64_t framebuffer_bytes; /**< 0 if there is no framebuffer. */
    KernelImage image;
};

/** @brief @return true for the region types base revision 4 direct maps. */
bool is_direct_mapped(RegionType type);

/**
 * @brief List the kernel address space as disjoint mappings.
 *
 * Direct-map pages are never executable. Those that alias text or rodata are
 * read-only, and the framebuffer is write-combining whether or not the memory
 * map lists it. The image's view of the stack guard page is left unmapped.
 *
 * @param out   Receives the mappings; capacity entries.
 * @param count Receives how many were written; 0 unless Ok.
 */
PlanResult plan_kernel_map(const PlanInput& input, Mapping* out, size_t capacity,
                           size_t& count);

/**
 * @brief Build fresh tables holding every mapping.
 * @param pml4_phys Set only on Ok. On failure the frames taken so far are not
 *                  returned: the only caller panics.
 */
PageResult build_tables(const PageTableOps& ops, const Mapping* mappings,
                        size_t count, uint64_t& pml4_phys);

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_KERNEL_MAP_H */
