/**
 * @file    src/arch/x86_64/cpuid.cpp
 * @brief   Turns CPUID registers into strings.
 * @usage   Pure logic, covered by host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/cpuid.h>
#include <chicken/lib/string.h>

namespace chicken::arch {

namespace {

/* --- Internal Constants --- */

constexpr uint32_t LEAF_FEATURES = 1;
constexpr uint32_t LEAF_STRUCTURED = 7;
constexpr uint32_t LEAF_EXTENDED_FEATURES = 0x80000001;
constexpr uint32_t LEAF_HYPERVISOR = 0x40000000;
constexpr uint32_t LEAF_EXTENDED_MAX = 0x80000000;
constexpr uint32_t LEAF_BRAND_FIRST = 0x80000002;
constexpr uint32_t LEAF_BRAND_LAST = 0x80000004;
constexpr uint32_t HYPERVISOR_BIT = 1u << 31;

/* --- Private Helpers --- */

bool bit(uint32_t value, unsigned index) { return ((value >> index) & 1) != 0; }

// Each leaf is read only if the CPU says it exists: an out-of-range query
// returns data from another leaf, which would look like features.
void read_features(CpuidQuery query, uint32_t max_basic, uint32_t max_extended,
                   CpuFeatures& out) {
    if (max_basic >= LEAF_FEATURES) {
        const CpuidRegisters r = query(LEAF_FEATURES);
        out.tsc = bit(r.edx, 4);
        out.msr = bit(r.edx, 5);
        out.pae = bit(r.edx, 6);
        out.apic = bit(r.edx, 9);
        out.sse = bit(r.edx, 25);
        out.sse2 = bit(r.edx, 26);
        out.x2apic = bit(r.ecx, 21);
        out.avx = bit(r.ecx, 28);
    }
    if (max_basic >= LEAF_STRUCTURED) {
        out.fsgsbase = bit(query(LEAF_STRUCTURED).ebx, 0); // subleaf 0
    }
    if (max_extended >= LEAF_EXTENDED_FEATURES) {
        const CpuidRegisters r = query(LEAF_EXTENDED_FEATURES);
        out.nx = bit(r.edx, 20);
        out.page_1g = bit(r.edx, 26);
    }
}

// Register bytes are characters, low byte first. Anything unprintable ends up
// as a space, so firmware oddities cannot disturb the console.
void unpack(uint32_t value, char* out) {
    for (int i = 0; i < 4; ++i) {
        const char c = static_cast<char>((value >> (8 * i)) & 0xFF);
        out[i] = (c == '\0' || (c >= ' ' && c <= '~')) ? c : ' ';
    }
}

void trim(char* text) {
    const char* start = text;
    while (*start == ' ') {
        ++start;
    }
    size_t length = strlen(start);
    while (length > 0 && start[length - 1] == ' ') {
        --length;
    }
    memmove(text, start, length);
    text[length] = '\0';
}

} // namespace

/* --- Public API --- */

void cpu_identify(CpuidQuery query, CpuInfo& out) {
    out = CpuInfo{};

    const CpuidRegisters basic = query(0);
    unpack(basic.ebx, out.vendor);
    unpack(basic.edx, out.vendor + 4);
    unpack(basic.ecx, out.vendor + 8);
    trim(out.vendor);

    // The brand leaves exist only if the CPU says its extended range covers them.
    const uint32_t max_extended = query(LEAF_EXTENDED_MAX).eax;
    read_features(query, basic.eax, max_extended, out.features);
    if (max_extended >= LEAF_BRAND_LAST) {
        char* cursor = out.brand;
        for (uint32_t leaf = LEAF_BRAND_FIRST; leaf <= LEAF_BRAND_LAST; ++leaf) {
            const CpuidRegisters r = query(leaf);
            const uint32_t values[] = {r.eax, r.ebx, r.ecx, r.edx};
            for (const uint32_t value : values) {
                unpack(value, cursor);
                cursor += 4;
            }
        }
        trim(out.brand);
    }

    if (basic.eax >= LEAF_FEATURES && (query(LEAF_FEATURES).ecx & HYPERVISOR_BIT) != 0) {
        out.hypervisor = true;
        const CpuidRegisters r = query(LEAF_HYPERVISOR);
        unpack(r.ebx, out.hypervisor_vendor);
        unpack(r.ecx, out.hypervisor_vendor + 4);
        unpack(r.edx, out.hypervisor_vendor + 8);
        trim(out.hypervisor_vendor);
    }
}

size_t cpu_feature_list(const CpuFeatures& f, char* buffer, size_t size) {
    const struct {
        bool present;
        const char* name;
    } flags[] = {{f.pae, "PAE"},       {f.msr, "MSR"},   {f.tsc, "TSC"},
                 {f.apic, "APIC"},     {f.x2apic, "x2APIC"},
                 {f.sse, "SSE"},       {f.sse2, "SSE2"}, {f.avx, "AVX"},
                 {f.fsgsbase, "FSGSBASE"}, {f.nx, "NX"}, {f.page_1g, "PDPE1GB"}};
    size_t length = str_copy(buffer, size, "");
    for (const auto& flag : flags) {
        if (flag.present) {
            if (length > 0) {
                str_append(buffer, size, " ");
            }
            length = str_append(buffer, size, flag.name);
        }
    }
    return length;
}

const char* hypervisor_name(const CpuInfo& info) {
    if (!info.hypervisor) {
        return "None";
    }
    const struct {
        const char* signature;
        const char* name;
    } known[] = {
        {"TCGTCGTCGTCG", "QEMU (TCG)"}, {"KVMKVMKVM", "KVM"},
        {"Microsoft Hv", "Hyper-V"},    {"VMwareVMware", "VMware"},
        {"VBoxVBoxVBox", "VirtualBox"}, {"XenVMMXenVMM", "Xen"}};
    for (const auto& entry : known) {
        if (strcmp(info.hypervisor_vendor, entry.signature) == 0) {
            return entry.name;
        }
    }
    return info.hypervisor_vendor[0] != '\0' ? info.hypervisor_vendor : "Unknown";
}

} // namespace chicken::arch
