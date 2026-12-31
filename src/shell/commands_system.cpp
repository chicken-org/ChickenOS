/**
 * @file    src/shell/commands_system.cpp
 * @brief   info, memmap, uptime and date.
 * @usage   Registered in command_table.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/cpuid.h>
#include <chicken/drivers/pit.h>
#include <chicken/drivers/rtc.h>
#include <chicken/graphics/console.h>
#include <chicken/graphics/framebuffer.h>
#include <chicken/kernel/boot_info.h>
#include <chicken/kernel/version.h>
#include <chicken/lib/human.h>
#include <chicken/lib/string.h>
#include <chicken/memory/early_allocator.h>
#include <chicken/memory/hhdm.h>
#include <chicken/memory/memory_map.h>
#include <chicken/shell/command.h>

namespace chicken::shell {

using graphics::g_console;

extern "C" char __kernel_start[];

namespace {

/* --- Internal Constants --- */

constexpr size_t LABEL_WIDTH = 14;
constexpr size_t SIZE_WIDTH = 9;
constexpr size_t TOTAL_WIDTH = 24;
constexpr const char* RULE = "----------------------------------------------------------\n";

/* --- Private Helpers --- */

void pad(size_t used, size_t width) {
    for (; used < width; ++used) {
        g_console.put_char(' ');
    }
}

// Starts a row of the info card.
void label(const char* name) {
    g_console.write("  ");
    g_console.write_colored(name, graphics::Color::Info);
    pad(strlen(name), LABEL_WIDTH);
}

void write_bytes(uint64_t bytes) {
    char text[HUMAN_BUFFER_SIZE];
    format_bytes_human(text, sizeof(text), bytes);
    g_console.write(text);
}

void write_hex(uint64_t value) {
    g_console.write("0x");
    g_console.write_uint(value, 16, 16);
}

void write_date(int64_t timestamp) {
    char text[HUMAN_BUFFER_SIZE];
    format_utc(text, sizeof(text), timestamp);
    g_console.write(text);
}

void count_row(const char* name, uint64_t value) {
    g_console.write("  ");
    g_console.write_colored(name, graphics::Color::Info);
    pad(strlen(name), TOTAL_WIDTH);
    g_console.write_uint(value);
    g_console.put_char('\n');
}

void total(const char* name, uint64_t bytes) {
    g_console.write("  ");
    g_console.write_colored(name, graphics::Color::Info);
    pad(strlen(name), TOTAL_WIDTH);
    write_bytes(bytes);
    g_console.put_char('\n');
}

} // namespace

/* --- Public API --- */

void command_info(const char*) {
    const graphics::FramebufferInfo& fb = graphics::g_framebuffer.info();
    const kernel::BootInfo& boot = kernel::boot_info();

    g_console.write_colored("ChickenOS system summary\n", graphics::Color::Accent);
    g_console.write_colored(RULE, graphics::Color::Accent);
    label("OS");
    g_console.write("ChickenOS v" CHICKEN_VERSION);
    g_console.put_char('\n');
    label("Kernel / Arch");
    g_console.write("Higher-half, " CHICKEN_ARCH "\n");
    label("CPU");
    g_console.write(boot.cpu.brand[0] != '\0' ? boot.cpu.brand : "Unnamed processor");
    g_console.put_char('\n');
    label("CPU vendor");
    g_console.write(boot.cpu.vendor);
    g_console.put_char('\n');
    label("Hypervisor");
    g_console.write(arch::hypervisor_name(boot.cpu));
    g_console.put_char('\n');
    char features[96];
    arch::cpu_feature_list(boot.cpu.features, features, sizeof(features));
    label("Features");
    g_console.write(features);
    g_console.put_char('\n');
    label("Firmware");
    g_console.write(kernel::firmware_name(boot.firmware));
    g_console.put_char('\n');
    label("Bootloader");
    g_console.write(boot.bootloader_name);
    g_console.put_char(' ');
    g_console.write(boot.bootloader_version);
    g_console.put_char('\n');
    label("Boot time");
    if (boot.has_boot_time) {
        write_date(boot.boot_time);
    } else {
        g_console.write("unknown");
    }
    g_console.put_char('\n');
    label("Memory");
    write_bytes(memory::memory_map_usable_bytes());
    g_console.write(" usable\n");
    label("Early heap");
    write_bytes(memory::early_allocator_free_bytes());
    g_console.write(" free\n");
    label("Display");
    g_console.write_uint(fb.width);
    g_console.put_char('x');
    g_console.write_uint(fb.height);
    g_console.put_char('x');
    g_console.write_uint(fb.bpp);
    g_console.write(", pitch ");
    g_console.write_uint(fb.pitch);
    g_console.write(", at ");
    write_hex(fb.address);
    g_console.put_char('\n');
    label("HHDM");
    write_hex(memory::hhdm_offset());
    g_console.put_char('\n');
    label("Kernel base");
    write_hex(reinterpret_cast<uint64_t>(__kernel_start));
    g_console.put_char('\n');
    label("ACPI RSDP");
    if (boot.rsdp_address != 0) {
        g_console.write("Present (");
        write_hex(boot.rsdp_address);
        g_console.write(")\n");
    } else {
        g_console.write("Absent\n");
    }
    g_console.write_colored(RULE, graphics::Color::Accent);
}

void command_date(const char*) {
    char text[HUMAN_BUFFER_SIZE];
    utc_time_t now;
    if (rtc_read(&now)) {
        format_utc_time(text, sizeof(text), &now);
        g_console.write(text);
        g_console.write(" (RTC)\n");
        return;
    }
    // Fallback: boot time plus the PIT count; it drifts as the PIT does.
    const kernel::BootInfo& boot = kernel::boot_info();
    int64_t stamp = 0;
    if (boot.has_boot_time &&
        timestamp_add(boot.boot_time, pit_uptime_seconds(), &stamp) &&
        format_utc(text, sizeof(text), stamp)) {
        g_console.write(text);
        g_console.write(" (boot + PIT)\n");
        return;
    }
    g_console.write_colored("date: no usable clock.\n", graphics::Color::Error);
}

void command_memmap(const char*) {
    g_console.write_colored("Base               Length             Size     Type\n",
                            graphics::Color::Info);
    for (size_t i = 0; i < memory::memory_map_count(); ++i) {
        const memory::Region& region = memory::memory_map_region(i);
        g_console.write("0x");
        g_console.write_uint(region.base, 16, 16);
        g_console.write(" 0x");
        g_console.write_uint(region.length, 16, 16);
        g_console.put_char(' ');
        char size[HUMAN_BUFFER_SIZE];
        format_bytes_human(size, sizeof(size), region.length);
        g_console.write(size);
        pad(strlen(size), SIZE_WIDTH);
        g_console.write(memory::memory_map_type_name(region.type));
        g_console.put_char('\n');
    }

    const memory::MemorySummary summary = memory::memory_map_summary();
    g_console.write_colored(RULE, graphics::Color::Accent);
    const memory::SanitizeStats& stats = memory::memory_map_sanitize_stats();
    count_row("Raw regions", stats.raw_count);
    count_row("Sanitized regions", stats.final_count);
    if (memory::memory_map_count() != stats.final_count) {
        count_row("After reclaim", memory::memory_map_count());
    }
    if (stats.overlaps_resolved > 0) {
        count_row("Overlaps resolved", stats.overlaps_resolved);
    }
    count_row("Merged", stats.merged_count);
    if (memory::memory_map_dropped() > 0) {
        count_row("Dropped", memory::memory_map_dropped());
    }
    total("Usable", summary.usable);
    total("Bootloader Reclaimable", summary.reclaimable);
    total("Reserved/Other", summary.other);
}

void command_uptime(const char*) {
    const uint64_t ticks = pit_ticks();
    const uint64_t seconds = ticks / PIT_FREQUENCY_HZ;
    char clock[HUMAN_BUFFER_SIZE];
    format_uptime(clock, sizeof(clock), seconds);
    g_console.write("Uptime ");
    g_console.write(clock);
    g_console.write(" (");
    g_console.write_uint(ticks);
    g_console.write(" ticks)\n");
}

} // namespace chicken::shell
