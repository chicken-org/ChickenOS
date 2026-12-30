/**
 * @file    src/arch/x86_64/gdt.cpp
 * @brief   Builds and installs the kernel GDT.
 * @usage   Replaces the temporary boot GDT during kernel start-up.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/arch/x86_64/gdt.h>

extern "C" void gdt_load(const void* pointer);

namespace {

/* --- Internal Constants --- */

struct __attribute__((packed)) DescriptorPointer {
    uint16_t limit;
    uint64_t base;
};

// Writable on purpose: the CPU sets the "accessed" bit when loading a segment.
uint64_t gdt[] = {
    0x0000000000000000, // mandatory null descriptor
    0x00AF9A000000FFFF, // 0x08: present, ring 0, code, L=1
    0x00CF92000000FFFF, // 0x10: present, ring 0, writable data
};

} // namespace

namespace chicken::arch {

/* --- Public API --- */

void gdt_init() {
    const DescriptorPointer pointer{sizeof(gdt) - 1,
                                    reinterpret_cast<uint64_t>(gdt)};
    gdt_load(&pointer);
}

} // namespace chicken::arch
