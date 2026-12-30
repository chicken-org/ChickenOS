/**
 * @file    src/arch/x86_64/idt.cpp
 * @brief   Builds and installs the Interrupt Descriptor Table.
 * @usage   Routes exceptions and hardware IRQs to the assembly stubs.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/arch/x86_64/gdt.h>
#include <chicken/arch/x86_64/idt.h>

extern "C" const uint64_t isr_stub_table[48];
extern "C" void idt_load(const void* pointer);

namespace {

/* --- Internal Constants --- */

constexpr uint8_t INTERRUPT_GATE = 0x8E; // present, ring 0, clears IF on entry
constexpr int STUB_COUNT = 48;

struct __attribute__((packed)) IdtEntry {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t ist;
    uint8_t type_attributes;
    uint16_t offset_middle;
    uint32_t offset_high;
    uint32_t reserved;
};

struct __attribute__((packed)) DescriptorPointer {
    uint16_t limit;
    uint64_t base;
};

IdtEntry idt[256]; // unused vectors stay non-present (zeroed)

/* --- Private Helpers --- */

void set_gate(int vector, uint64_t handler) {
    idt[vector] = {static_cast<uint16_t>(handler),
                   chicken::arch::KERNEL_CODE_SELECTOR,
                   0,
                   INTERRUPT_GATE,
                   static_cast<uint16_t>(handler >> 16),
                   static_cast<uint32_t>(handler >> 32),
                   0};
}

} // namespace

namespace chicken::arch {

/* --- Public API --- */

void idt_init() {
    for (int vector = 0; vector < STUB_COUNT; ++vector) {
        set_gate(vector, isr_stub_table[vector]);
    }
    const DescriptorPointer pointer{sizeof(idt) - 1,
                                    reinterpret_cast<uint64_t>(idt)};
    idt_load(&pointer);
}

} // namespace chicken::arch
