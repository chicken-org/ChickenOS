/**
 * @file    src/arch/x86_64/cpuid.cpp
 * @brief   Turns CPUID registers into strings.
 * @usage   Pure logic, covered by host tests.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/arch/x86_64/cpuid.h>
#include <chicken/lib/string.h>

namespace chicken::arch {

namespace {

/* --- Internal Constants --- */

constexpr uint32_t LEAF_FEATURES = 1;
constexpr uint32_t LEAF_HYPERVISOR = 0x40000000;
constexpr uint32_t LEAF_EXTENDED_MAX = 0x80000000;
constexpr uint32_t LEAF_BRAND_FIRST = 0x80000002;
constexpr uint32_t LEAF_BRAND_LAST = 0x80000004;
constexpr uint32_t HYPERVISOR_BIT = 1u << 31;

/* --- Private Helpers --- */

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
    if (query(LEAF_EXTENDED_MAX).eax >= LEAF_BRAND_LAST) {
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
