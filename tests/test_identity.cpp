/**
 * @file    tests/test_identity.cpp
 * @brief   Tests for CPUID decoding, dates, log tags and memory totals.
 * @usage   Part of `make test`.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/cpuid.h>
#include <chicken/kernel/boot_info.h>
#include <chicken/kernel/log.h>
#include <chicken/lib/human.h>
#include <chicken/lib/string.h>
#include <chicken/memory/memory_map.h>

#include "test.h"

using namespace chicken;

namespace {

bool same(const char* a, const char* b) { return strcmp(a, b) == 0; }

uint32_t pack(const char* s) {
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(static_cast<uint8_t>(s[i])) << (8 * i);
    return v;
}

// A scripted processor.
uint32_t g_max_basic, g_max_extended, g_feature_ecx;
char g_brand[49];

arch::CpuidRegisters fake(uint32_t leaf) {
    if (leaf == 0) return {g_max_basic, pack("Genu"), pack("ntel"), pack("ineI")};
    if (leaf == 1) return {0, 0, g_feature_ecx, 0};
    if (leaf == 0x40000000) return {0, pack("KVMK"), pack("VMKV"), pack("M\0\0\0")};
    if (leaf == 0x80000000) return {g_max_extended, 0, 0, 0};
    if (leaf == 7 || leaf == 0x80000001) return {0, 0, 0, 0}; // no feature bits
    CHECK(leaf >= 0x80000002 && leaf <= 0x80000004 && leaf <= g_max_extended);
    const char* p = g_brand + (leaf - 0x80000002) * 16;
    return {pack(p), pack(p + 4), pack(p + 8), pack(p + 12)};
}

void test_cpuid() {
    memset(g_brand, 0, sizeof(g_brand));
    str_copy(g_brand, sizeof(g_brand), "    Coop CPU 9000   ");
    g_max_basic = 1;
    g_max_extended = 0x80000004;
    g_feature_ecx = 1u << 31;
    arch::CpuInfo cpu;
    arch::cpu_identify(fake, cpu);
    CHECK(same(cpu.vendor, "GenuineIntel") && same(cpu.brand, "Coop CPU 9000"));
    CHECK(cpu.hypervisor && same(arch::hypervisor_name(cpu), "KVM"));

    memset(g_brand, 'x', 48); // full length, no terminator from the CPU
    arch::cpu_identify(fake, cpu);
    CHECK(strlen(cpu.brand) == 48);

    g_max_extended = 0x80000001; // brand leaves absent: must not be queried
    g_feature_ecx = 0;
    arch::cpu_identify(fake, cpu);
    CHECK(same(cpu.brand, "") && !cpu.hypervisor && same(arch::hypervisor_name(cpu), "None"));
}

void test_dates_and_names() {
    char out[HUMAN_BUFFER_SIZE];
    CHECK(format_utc(out, sizeof(out), 1798540485) && same(out, "2026-12-29 10:34:45 UTC"));
    CHECK(!format_utc(out, sizeof(out), -5) && same(out, "unknown"));
    char small[11];
    CHECK(format_utc(small, sizeof(small), 0) && same(small, "1970-01-01"));
    CHECK(same(kernel::firmware_name(kernel::Firmware::Uefi64), "UEFI (64-bit)"));
    CHECK(same(kernel::firmware_name(kernel::Firmware::Unknown), "Unknown"));
}

void test_log_tags() {
    using kernel::LogLevel;
    LogLevel level = LogLevel::Info;
    CHECK(kernel::log_tag_match("[FAIL] x", level) == 7 && level == LogLevel::Fail);
    CHECK(kernel::log_tag_match("[OK]   x", level) == 7 && level == LogLevel::Ok);
    CHECK(kernel::log_tag_match("[OK", level) == 0 && kernel::log_tag_match("", level) == 0);
}

void test_memory_summary() {
    using memory::RegionType;
    memory::memory_map_reset();
    memory::memory_map_add({0, 100, RegionType::Usable});
    memory::memory_map_add({100, 20, RegionType::BootloaderReclaimable});
    memory::memory_map_add({200, 7, RegionType::Framebuffer});
    memory::memory_map_add({300, 3, RegionType::Reserved});
    const memory::MemorySummary s = memory::memory_map_summary();
    CHECK(s.usable == 100 && s.reclaimable == 20 && s.other == 10);
    memory::memory_map_reset();
}

} // namespace

void test_identity() {
    test_cpuid();
    test_dates_and_names();
    test_log_tags();
    test_memory_summary();
}
