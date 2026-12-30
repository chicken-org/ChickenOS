/**
 * @file    src/arch/x86_64/gdt.cpp
 * @brief   Builds and installs the kernel GDT.
 * @usage   Replaces the temporary boot GDT during kernel start-up.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/gdt.h>

extern "C" void gdt_load(const void* pointer);

namespace {

/* --- Internal Constants --- */

struct __attribute__((packed)) DescriptorPointer {
    uint16_t limit;
    uint64_t base;
};

// Writable on purpose: the CPU sets the "accessed" bit when loading a segment,
// and ltr turns the TSS type from 0x89 (available) into 0x8B (busy).
uint64_t gdt[] = {
    0x0000000000000000, // mandatory null descriptor
    0x00AF9A000000FFFF, // 0x08: present, ring 0, code, L=1
    0x00CF92000000FFFF, // 0x10: present, ring 0, writable data
    0, 0,               // 0x18: TSS, filled by gdt_install_tss()
};

static_assert(chicken::arch::TSS_SELECTOR / sizeof(uint64_t) + 2 ==
                  sizeof(gdt) / sizeof(gdt[0]),
              "the TSS descriptor takes the last two slots");

} // namespace

namespace chicken::arch {

/* --- Public API --- */

void gdt_init() {
    const DescriptorPointer pointer{sizeof(gdt) - 1,
                                    reinterpret_cast<uint64_t>(gdt)};
    gdt_load(&pointer);
}

void gdt_install_tss(const SystemDescriptor& descriptor) {
    constexpr int slot = TSS_SELECTOR / sizeof(uint64_t);
    gdt[slot] = descriptor.low;
    gdt[slot + 1] = descriptor.high;
}

} // namespace chicken::arch
