/**
 * @file    tests/test_kernel_map.cpp
 * @brief   Tests for the kernel address space plan and its tables.
 * @usage   Part of `make test`.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/kernel_map.h>

#include "test.h"

using namespace chicken::memory;

namespace {

/* --- Internal Constants --- */

constexpr uint64_t HHDM = 0xFFFF800000000000ull;
constexpr uint64_t BASE = 0xFFFFFFFF80000000ull;
constexpr uint64_t PHYS = 0x200000;
constexpr uint64_t FB_PHYS = 0xE0000000;
constexpr uint64_t P = PAGE_SIZE;

constexpr KernelImage IMAGE{BASE,         PHYS,         BASE,         BASE + P,
                            BASE + P,     BASE + 3 * P, BASE + 3 * P, BASE + 5 * P,
                            BASE + 5 * P, BASE + 8 * P, BASE + 6 * P};

/** One region of every type, 16 pages each. The kernel is in the fifth. */
constexpr Region REGIONS[] = {
    {0x0, 16 * P, RegionType::Usable},
    {0x20000, 16 * P, RegionType::Reserved},
    {0x40000, 16 * P, RegionType::BadMemory},
    {0x60000, 16 * P, RegionType::BootloaderReclaimable},
    {PHYS, 16 * P, RegionType::ExecutableAndModules},
    {0x300000, 16 * P, RegionType::ReservedMapped},
    {0x320000, 16 * P, RegionType::AcpiReclaimable},
    {0x340000, 16 * P, RegionType::AcpiNvs},
    {FB_PHYS, 16 * P, RegionType::Framebuffer},
};
constexpr size_t REGION_COUNT = sizeof(REGIONS) / sizeof(REGIONS[0]);

/* --- Private Helpers --- */

PlanInput sample() {
    return {REGIONS, REGION_COUNT, HHDM, HHDM + FB_PHYS, 3 * P + 4, IMAGE};
}

struct Planned {
    Mapping maps[KERNEL_MAP_CAPACITY];
    size_t count = 0;
    PlanResult result;

    explicit Planned(const PlanInput& input) {
        result = plan_kernel_map(input, maps, KERNEL_MAP_CAPACITY, count);
    }
    /** The mapping holding an address, or null. */
    const Mapping* at(uint64_t virt) const {
        for (size_t i = 0; i < count; ++i) {
            if (virt - maps[i].virt < maps[i].length) {
                return &maps[i];
            }
        }
        return nullptr;
    }
    bool has(uint64_t virt, uint64_t phys, uint64_t flags) const {
        const Mapping* m = at(virt);
        return m != nullptr && m->phys + (virt - m->virt) == phys && m->flags == flags;
    }
};

/* --- Tests --- */

void test_image_sections() {
    const Planned plan(sample());
    CHECK(plan.result == PlanResult::Ok);
    CHECK(plan.has(BASE, PHYS, MAP_DATA));
    CHECK(plan.has(BASE + P, PHYS + P, MAP_TEXT));
    CHECK(plan.has(BASE + 2 * P, PHYS + 2 * P, MAP_TEXT));
    CHECK(plan.has(BASE + 3 * P, PHYS + 3 * P, MAP_RODATA));
    CHECK(plan.has(BASE + 5 * P, PHYS + 5 * P, MAP_DATA));
    CHECK(plan.has(BASE + 7 * P, PHYS + 7 * P, MAP_DATA));
    CHECK(plan.at(BASE + 8 * P) == nullptr);
}

void test_direct_map() {
    const Planned plan(sample());
    const uint64_t mapped[] = {0x0, 0x60000, PHYS, 0x300000, 0x320000, 0x340000};
    for (const uint64_t phys : mapped) {
        CHECK(plan.has(HHDM + phys, phys, MAP_DATA));
    }
    CHECK(plan.at(HHDM + 0x20000) == nullptr); // reserved
    CHECK(plan.at(HHDM + 0x40000) == nullptr); // bad memory
    CHECK(plan.at(HHDM + 0x10000) == nullptr); // hole
    CHECK(plan.at(0) == nullptr);
    CHECK(plan.at(PHYS) == nullptr); // no identity map

    // The kernel's own memory, seen through the direct map.
    CHECK(plan.has(HHDM + PHYS, PHYS, MAP_DATA));
    for (uint64_t page = 1; page < 5; ++page) {
        CHECK(plan.has(HHDM + PHYS + page * P, PHYS + page * P, MAP_RODATA));
    }
    CHECK(plan.has(HHDM + PHYS + 5 * P, PHYS + 5 * P, MAP_DATA));
}

void test_framebuffer_mapping() {
    const Planned plan(sample());
    // 3 pages and 4 bytes round up to 4; the rest of the region is also WC.
    CHECK(plan.has(HHDM + FB_PHYS, FB_PHYS, MAP_FRAMEBUFFER));
    CHECK(plan.has(HHDM + FB_PHYS + 3 * P, FB_PHYS + 3 * P, MAP_FRAMEBUFFER));
    CHECK(plan.has(HHDM + FB_PHYS + 15 * P, FB_PHYS + 15 * P, MAP_FRAMEBUFFER));

    PlanInput unlisted = sample(); // below the image and in no region
    unlisted.framebuffer_virt = HHDM + 0x100000;
    const Planned other(unlisted);
    CHECK(other.result == PlanResult::Ok);
    CHECK(other.has(HHDM + 0x100000, 0x100000, MAP_FRAMEBUFFER));
    CHECK(other.has(HHDM + PHYS + P, PHYS + P, MAP_RODATA));

    PlanInput none = sample();
    none.framebuffer_bytes = 0;
    CHECK(Planned(none).result == PlanResult::Ok);
}

void test_invariants() {
    const Planned plan(sample());
    for (size_t i = 0; i < plan.count; ++i) {
        const Mapping& m = plan.maps[i];
        CHECK((m.flags & PAGE_WRITABLE) == 0 || (m.flags & PAGE_NO_EXECUTE) != 0);
        CHECK(m.virt >= HHDM && m.length != 0);
        CHECK(m.virt >= BASE || (m.flags & PAGE_NO_EXECUTE) != 0);
        for (size_t j = i + 1; j < plan.count; ++j) {
            const Mapping& n = plan.maps[j];
            CHECK(m.virt + m.length <= n.virt || n.virt + n.length <= m.virt);
        }
    }
}

void test_rejected_input() {
    PlanInput input = sample();
    input.image.phys_base = 0; // the loader did not answer
    CHECK(Planned(input).result == PlanResult::BadImage);
    input = sample();
    input.image.text_end += 1;
    CHECK(Planned(input).result == PlanResult::BadImage);
    input = sample();
    input.hhdm_offset = 0;
    CHECK(Planned(input).result == PlanResult::BadHhdm);
    input = sample();
    input.framebuffer_virt = 0x1000;
    CHECK(Planned(input).result == PlanResult::BadFramebuffer);
    input = sample();
    input.framebuffer_virt = HHDM + PHYS + P; // on top of the kernel's code
    CHECK(Planned(input).result == PlanResult::BadFramebuffer);

    const Region unaligned[] = {{0x1800, P, RegionType::Usable}};
    input = sample();
    input.regions = unaligned;
    input.region_count = 1;
    const Planned bad(input);
    CHECK(bad.result == PlanResult::BadRegion && bad.count == 0);

    Mapping few[3];
    size_t count = 7;
    CHECK(plan_kernel_map(sample(), few, 3, count) == PlanResult::TooManyMappings);
    CHECK(count == 0);
}

/** Just enough table memory for the sample plan. */
struct Tables {
    static constexpr size_t FRAMES = 32;
    static constexpr uint64_t FIRST = 0x100000;
    alignas(4096) uint64_t frames[FRAMES][PAGE_TABLE_ENTRIES] = {};
    size_t used = 0;
    size_t limit = FRAMES;
    PageTableOps ops{this, allocate, nullptr, reach};

    static bool allocate(void* context, uint64_t& out_phys) {
        auto& t = *static_cast<Tables*>(context);
        if (t.used == t.limit) {
            return false;
        }
        out_phys = FIRST + t.used++ * P;
        return true;
    }
    static void* reach(void* context, uint64_t phys) {
        return static_cast<Tables*>(context)->frames[(phys - FIRST) / P];
    }
};

void test_stack_guard() {
    const Planned plan(sample());
    CHECK(plan.at(BASE + 6 * P) == nullptr);
    CHECK(plan.at(BASE + 7 * P - 1) == nullptr);
    CHECK(plan.has(BASE + 6 * P - 1, PHYS + 6 * P - 1, MAP_DATA)); // below
    CHECK(plan.has(BASE + 7 * P, PHYS + 7 * P, MAP_DATA));         // above
    CHECK(plan.has(HHDM + PHYS + 6 * P, PHYS + 6 * P, MAP_DATA));

    Tables tables;
    uint64_t pml4 = 0;
    Translation t{};
    CHECK(build_tables(tables.ops, plan.maps, plan.count, pml4) == PageResult::Ok);
    CHECK(translate(tables.ops, pml4, BASE + 6 * P, t) == PageResult::NotMapped);
    const uint64_t neighbours[] = {BASE + 5 * P, BASE + 7 * P};
    for (const uint64_t page : neighbours) {
        CHECK(translate(tables.ops, pml4, page, t) == PageResult::Ok);
        CHECK((t.flags & PAGE_WRITABLE) != 0 && (t.flags & PAGE_NO_EXECUTE) != 0);
    }

    // A guard at either end of data leaves one run; outside data is refused.
    PlanInput input = sample();
    input.image.stack_guard = BASE + 5 * P;
    CHECK(Planned(input).result == PlanResult::Ok);
    input.image.stack_guard = BASE + 7 * P;
    CHECK(Planned(input).result == PlanResult::Ok);
    const uint64_t bad[] = {0, BASE + 4 * P, BASE + 8 * P, BASE + 6 * P + 8};
    for (const uint64_t guard : bad) {
        input.image.stack_guard = guard;
        CHECK(Planned(input).result == PlanResult::BadImage);
    }
}

void test_built_tables() {
    const Planned plan(sample());
    Tables tables;
    uint64_t pml4 = 0;
    CHECK(build_tables(tables.ops, plan.maps, plan.count, pml4) == PageResult::Ok);

    Translation t{};
    CHECK(translate(tables.ops, pml4, 0, t) == PageResult::NotMapped);
    CHECK(translate(tables.ops, pml4, BASE + P, t) == PageResult::Ok);
    CHECK(t.phys == PHYS + P && (t.flags & (PAGE_WRITABLE | PAGE_NO_EXECUTE)) == 0);
    CHECK(translate(tables.ops, pml4, HHDM + PHYS + P, t) == PageResult::Ok);
    CHECK((t.flags & PAGE_WRITABLE) == 0 && (t.flags & PAGE_NO_EXECUTE) != 0);
    CHECK(translate(tables.ops, pml4, HHDM + FB_PHYS, t) == PageResult::Ok);
    CHECK((t.flags & PAGE_PAT) != 0 && (t.flags & PAGE_WRITE_THROUGH) != 0);
    CHECK((t.flags & PAGE_CACHE_DISABLE) == 0);

    // Running out half way must not hand back a root that could be loaded.
    Tables small;
    small.limit = 5;
    uint64_t partial = 0;
    CHECK(build_tables(small.ops, plan.maps, plan.count, partial) ==
          PageResult::OutOfMemory);
    CHECK(partial == 0);
}

} // namespace

/* --- Public API --- */

void test_kernel_map() {
    test_image_sections();
    test_direct_map();
    test_framebuffer_mapping();
    test_invariants();
    test_rejected_input();
    test_built_tables();
    test_stack_guard();
}
