/**
 * @file    src/arch/x86_64/paging_switch.cpp
 * @brief   The control register and MSR writes of the address space switch.
 * @usage   Privileged; the tables themselves come from kernel_map.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/paging_switch.h>

namespace chicken::arch {

namespace {

/* --- Internal Constants --- */

constexpr uint32_t MSR_EFER = 0xC0000080;
constexpr uint64_t EFER_NXE = 1ull << 11;
constexpr uint64_t CR0_WP = 1ull << 16;
constexpr uint64_t CR4_PGE = 1ull << 7;
constexpr uint64_t CR4_LA57 = 1ull << 12;

/* --- Private Helpers --- */

uint64_t read_msr(uint32_t msr) {
    uint32_t low, high;
    asm volatile("rdmsr" : "=a"(low), "=d"(high) : "c"(msr));
    return (static_cast<uint64_t>(high) << 32) | low;
}

void write_msr(uint32_t msr, uint64_t value) {
    asm volatile("wrmsr"
                 :
                 : "c"(msr), "a"(static_cast<uint32_t>(value)),
                   "d"(static_cast<uint32_t>(value >> 32))
                 : "memory");
}

uint64_t read_cr0() {
    uint64_t value;
    asm volatile("mov %%cr0, %0" : "=r"(value));
    return value;
}

uint64_t read_cr4() {
    uint64_t value;
    asm volatile("mov %%cr4, %0" : "=r"(value));
    return value;
}

void write_cr0(uint64_t value) { asm volatile("mov %0, %%cr0" : : "r"(value) : "memory"); }
void write_cr3(uint64_t value) { asm volatile("mov %0, %%cr3" : : "r"(value) : "memory"); }
void write_cr4(uint64_t value) { asm volatile("mov %0, %%cr4" : : "r"(value) : "memory"); }

} // namespace

/* --- Public API --- */

bool paging_switch(uint64_t pml4_phys) {
    const uint64_t cr4 = read_cr4();
    // A 4-level root would be read as a 5-level one.
    if ((cr4 & CR4_LA57) != 0) {
        return false;
    }
    // First, or the NX bits in the new tables are reserved bits and fault.
    write_msr(MSR_EFER, read_msr(MSR_EFER) | EFER_NXE);
    write_cr0(read_cr0() | CR0_WP);
    // Global entries survive a CR3 load, and the loader may have made some.
    // Clearing PGE flushes them; it goes back on afterwards.
    write_cr4(cr4 & ~CR4_PGE);
    write_cr3(pml4_phys);
    write_cr4(cr4);
    return true;
}

} // namespace chicken::arch
