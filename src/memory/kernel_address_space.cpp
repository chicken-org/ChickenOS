/**
 * @file    src/memory/kernel_address_space.cpp
 * @brief   Feeds the plan with the real machine and switches to the result.
 * @usage   Table frames come from the PMM, through the loader's direct map.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/paging_switch.h>
#include <chicken/memory/kernel_address_space.h>
#include <chicken/memory/kernel_map.h>
#include <chicken/memory/paging.h>

extern "C" char __requests_start[], __requests_end[], __text_start[], __text_end[],
    __rodata_start[], __rodata_end[], __data_start[], __kernel_end[], kernel_stack_guard[];

namespace chicken::memory {

namespace {

/* --- Internal Constants --- */

Mapping mappings[KERNEL_MAP_CAPACITY]; // too large for the kernel stack

/* --- Private Helpers --- */

uint64_t address(const char* symbol) { return reinterpret_cast<uint64_t>(symbol); }

PlanInput describe(const kernel::BootInfo& info) {
    const uint64_t framebuffer_bytes =
        info.has_framebuffer ? info.framebuffer.pitch * info.framebuffer.height : 0;
    return {memory_map_data(),
            memory_map_count(),
            info.hhdm_offset,
            info.framebuffer.address,
            framebuffer_bytes,
            {info.kernel_virt_base, info.kernel_phys_base,
             address(__requests_start), address(__requests_end),
             address(__text_start), address(__text_end),
             address(__rodata_start), address(__rodata_end),
             address(__data_start), address(__kernel_end),
             address(kernel_stack_guard)}};
}

const char* plan_error(PlanResult result) {
    switch (result) {
        case PlanResult::Ok: return nullptr;
        case PlanResult::BadImage: return "kernel page tables: bad kernel load address";
        case PlanResult::BadHhdm: return "kernel page tables: bad direct map offset";
        case PlanResult::BadFramebuffer:
            return "kernel page tables: framebuffer outside the direct map";
        case PlanResult::BadRegion: return "kernel page tables: bad memory region";
        case PlanResult::TooManyMappings:
            return "kernel page tables: too many mappings";
    }
    return "kernel page tables: planning failed";
}

} // namespace

/* --- Public API --- */

const char* kernel_address_space_init(const kernel::BootInfo& info) {
    if (!info.cpu.features.nx) {
        return "kernel page tables: this CPU has no NX (enable PAE/NX in the VM)";
    }
    size_t count = 0;
    const PlanResult planned =
        plan_kernel_map(describe(info), mappings, KERNEL_MAP_CAPACITY, count);
    if (planned != PlanResult::Ok) {
        return plan_error(planned);
    }
    uint64_t pml4 = 0;
    const PageResult built =
        build_tables(kernel_page_table_ops(), mappings, count, pml4);
    if (built != PageResult::Ok) {
        return built == PageResult::OutOfMemory
                   ? "kernel page tables: out of physical memory"
                   : "kernel page tables: a mapping was rejected";
    }
    if (!arch::paging_switch(pml4)) {
        return "kernel page tables: 5-level paging is active";
    }
    return nullptr;
}

} // namespace chicken::memory
