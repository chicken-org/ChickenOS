/**
 * @file    src/memory/kernel_map.cpp
 * @brief   Plans the kernel address space and builds its tables.
 * @usage   No privileged instructions; exercised by host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/kernel_map.h>

namespace chicken::memory {

namespace {

/* --- Internal Constants --- */

/** First address of the higher half; nothing is mapped below it. */
constexpr uint64_t HIGHER_HALF = 0xFFFF800000000000ull;
/** One past the highest physical address an entry can hold. */
constexpr uint64_t PHYS_LIMIT = PAGE_ADDR_MASK + PAGE_SIZE;

/** A physical range [start, end) that gets its own flags in the direct map. */
struct Override {
    uint64_t start, end, flags;
};

/** Appends to the caller's array, remembering if it ever overflowed. */
struct Plan {
    Mapping* out;
    size_t capacity;
    size_t count = 0;
    bool full = false;

    void add(uint64_t virt, uint64_t phys, uint64_t length, uint64_t flags) {
        if (length == 0) {
            return;
        }
        if (count == capacity) {
            full = true;
            return;
        }
        out[count++] = {virt, phys, length, flags};
    }
};

/* --- Private Helpers --- */

bool aligned(uint64_t value) { return value % PAGE_SIZE == 0; }

/** The region types base revision 4 puts in the direct map. */
bool is_direct_mapped(RegionType type) {
    switch (type) {
        case RegionType::Usable:
        case RegionType::BootloaderReclaimable:
        case RegionType::ExecutableAndModules:
        case RegionType::Framebuffer:
        case RegionType::ReservedMapped:
        case RegionType::AcpiReclaimable:
        case RegionType::AcpiNvs: return true;
        case RegionType::Reserved:
        case RegionType::BadMemory: break;
    }
    return false;
}

bool image_is_sane(const KernelImage& k) {
    const uint64_t bounds[] = {k.requests_start, k.requests_end, k.text_start,
                               k.text_end,       k.rodata_start, k.rodata_end,
                               k.data_start,     k.data_end};
    uint64_t previous = k.virt_base;
    for (const uint64_t bound : bounds) {
        // Ascending order also guarantees that no two sections share a page.
        if (!aligned(bound) || bound < previous) {
            return false;
        }
        previous = bound;
    }
    if (!aligned(k.stack_guard) || k.stack_guard < k.data_start ||
        k.stack_guard >= k.data_end) {
        return false;
    }
    return k.virt_base >= HIGHER_HALF && k.phys_base != 0 && aligned(k.phys_base) &&
           k.phys_base < PHYS_LIMIT &&
           k.data_end - k.virt_base <= PHYS_LIMIT - k.phys_base;
}

/** Add [start, end) of physical memory to the direct map. */
void add_direct(Plan& plan, uint64_t hhdm, uint64_t start, uint64_t end,
                uint64_t flags) {
    if (start < end) {
        plan.add(hhdm + start, start, end - start, flags);
    }
}

/** Map a region around the overrides, which are sorted and disjoint. */
void add_region(Plan& plan, uint64_t hhdm, uint64_t start, uint64_t end,
                uint64_t flags, const Override* overrides, size_t override_count) {
    for (size_t i = 0; i < override_count; ++i) {
        const Override& o = overrides[i];
        if (o.end <= start || o.start >= end) {
            continue;
        }
        add_direct(plan, hhdm, start, o.start < end ? o.start : end, flags);
        start = o.end;
    }
    add_direct(plan, hhdm, start, end, flags);
}

} // namespace

/* --- Public API --- */

PlanResult plan_kernel_map(const PlanInput& input, Mapping* out, size_t capacity,
                           size_t& count) {
    count = 0;
    const KernelImage& k = input.image;
    if (!image_is_sane(k)) {
        return PlanResult::BadImage;
    }
    const uint64_t hhdm = input.hhdm_offset;
    if (hhdm < HIGHER_HALF || !aligned(hhdm)) {
        return PlanResult::BadHhdm;
    }
    // Physical addresses the direct map can hold without reaching the image.
    if (hhdm >= k.virt_base) {
        return PlanResult::BadHhdm;
    }
    const uint64_t room = k.virt_base - hhdm;
    const uint64_t limit = room < PHYS_LIMIT ? room : PHYS_LIMIT;

    Override overrides[2];
    size_t override_count = 0;
    const auto physical = [&k](uint64_t virt) {
        return k.phys_base + (virt - k.virt_base);
    };
    // One run, so nothing between text and rodata stays writable either.
    if (k.rodata_end > k.text_start) {
        overrides[override_count++] = {physical(k.text_start), physical(k.rodata_end),
                                       MAP_RODATA};
    }
    if (input.framebuffer_bytes != 0) {
        const uint64_t virt = input.framebuffer_virt;
        if (virt < hhdm || virt - hhdm >= limit ||
            input.framebuffer_bytes > limit - (virt - hhdm)) {
            return PlanResult::BadFramebuffer;
        }
        const uint64_t first = virt - hhdm;
        const uint64_t last = first + input.framebuffer_bytes - 1;
        const Override framebuffer{first - first % PAGE_SIZE,
                                   last - last % PAGE_SIZE + PAGE_SIZE,
                                   MAP_FRAMEBUFFER};
        size_t at = override_count;
        if (override_count != 0) {
            const Override& image = overrides[0];
            if (framebuffer.start < image.end && image.start < framebuffer.end) {
                return PlanResult::BadFramebuffer;
            }
            if (framebuffer.start < image.start) {
                overrides[1] = image;
                at = 0;
            }
        }
        overrides[at] = framebuffer;
        ++override_count;
    }

    Plan plan{out, capacity};
    const auto section = [&](uint64_t start, uint64_t end, uint64_t flags) {
        plan.add(start, physical(start), end - start, flags);
    };
    section(k.requests_start, k.requests_end, MAP_DATA);
    section(k.text_start, k.text_end, MAP_TEXT);
    section(k.rodata_start, k.rodata_end, MAP_RODATA);
    // Around the guard. The direct map still covers its frame, but the stack
    // runs at the image address, so an overflow faults.
    section(k.data_start, k.stack_guard, MAP_DATA);
    section(k.stack_guard + PAGE_SIZE, k.data_end, MAP_DATA);

    for (size_t i = 0; i < override_count; ++i) {
        add_direct(plan, hhdm, overrides[i].start, overrides[i].end,
                   overrides[i].flags);
    }
    uint64_t previous_end = 0;
    for (size_t i = 0; i < input.region_count; ++i) {
        const Region& r = input.regions[i];
        if (!is_direct_mapped(r.type)) {
            continue;
        }
        if (r.length == 0 || !aligned(r.base) || !aligned(r.length) ||
            r.base < previous_end || r.base >= limit || r.length > limit - r.base) {
            return PlanResult::BadRegion;
        }
        previous_end = r.base + r.length;
        add_region(plan, hhdm, r.base, previous_end,
                   r.type == RegionType::Framebuffer ? MAP_FRAMEBUFFER : MAP_DATA,
                   overrides, override_count);
    }
    if (plan.full) {
        return PlanResult::TooManyMappings;
    }
    count = plan.count;
    return PlanResult::Ok;
}

PageResult build_tables(const PageTableOps& ops, const Mapping* mappings,
                        size_t count, uint64_t& pml4_phys) {
    if (ops.alloc_table == nullptr) {
        return PageResult::NullCallback;
    }
    uint64_t root = 0;
    if (!ops.alloc_table(ops.context, root)) {
        return PageResult::OutOfMemory;
    }
    for (size_t i = 0; i < count; ++i) {
        const Mapping& m = mappings[i];
        const PageResult result =
            map_range(ops, root, m.virt, m.phys, m.length, m.flags);
        if (result != PageResult::Ok) {
            return result;
        }
    }
    pml4_phys = root;
    return PageResult::Ok;
}

} // namespace chicken::memory
