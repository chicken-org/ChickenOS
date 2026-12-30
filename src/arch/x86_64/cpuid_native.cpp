/**
 * @file    src/arch/x86_64/cpuid_native.cpp
 * @brief   The CPUID instruction itself.
 * @usage   Kernel only; cpuid.cpp does the decoding.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/cpuid.h>

namespace chicken::arch {

namespace {

/* --- Private Helpers --- */

CpuidRegisters query(uint32_t leaf) {
    CpuidRegisters r{};
    __asm__ volatile("cpuid" : "=a"(r.eax), "=b"(r.ebx), "=c"(r.ecx), "=d"(r.edx)
                     : "a"(leaf), "c"(0));
    return r;
}

} // namespace

/* --- Public API --- */

void cpu_detect(CpuInfo& out) { cpu_identify(query, out); }

} // namespace chicken::arch
