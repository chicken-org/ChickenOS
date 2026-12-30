/**
 * @file    include/chicken/arch/x86_64/cpuid.h
 * @brief   CPU identification through CPUID.
 * @usage   Filled once at boot; shown by the banner and info.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#ifndef CHICKEN_ARCH_X86_64_CPUID_H
#define CHICKEN_ARCH_X86_64_CPUID_H

#include <stdint.h>

namespace chicken::arch {

/** @brief Registers returned by one CPUID query. */
struct CpuidRegisters {
    uint32_t eax, ebx, ecx, edx;
};

/** @brief Executes CPUID for a leaf (subleaf 0). Tests supply a fake. */
using CpuidQuery = CpuidRegisters (*)(uint32_t leaf);

/** @brief Identity of the processor; every string is NUL-terminated. */
struct CpuInfo {
    char vendor[13];            /**< Leaf 0 signature. */
    char brand[49];             /**< Trimmed marketing name; empty if unsupported. */
    bool hypervisor;            /**< Leaf 1 ECX bit 31. */
    char hypervisor_vendor[13]; /**< Leaf 0x40000000 signature; empty on bare metal. */
};

/** @brief Decode CPUID results. @param query Source of registers. @param out Result. */
void cpu_identify(CpuidQuery query, CpuInfo& out);
/** @brief Identify the running CPU. @param out Result. */
void cpu_detect(CpuInfo& out);
/** @brief Friendly hypervisor name. @param info Identity. @return Name, the raw signature, or "None". */
const char* hypervisor_name(const CpuInfo& info);

} // namespace chicken::arch

#endif /* CHICKEN_ARCH_X86_64_CPUID_H */
