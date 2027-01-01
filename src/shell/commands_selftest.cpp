/**
 * @file    src/shell/commands_selftest.cpp
 * @brief   selftest: live checks of drivers, CPU and display.
 * @usage   Registered in command_table.cpp.
 *
 * Copyright (c) 2026 Muhammad Nouraei.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/idt.h>
#include <chicken/arch/x86_64/tss.h>
#include <chicken/drivers/keyboard.h>
#include <chicken/drivers/pit.h>
#include <chicken/drivers/rtc.h>
#include <chicken/drivers/serial.h>
#include <chicken/graphics/console.h>
#include <chicken/graphics/font.h>
#include <chicken/graphics/framebuffer.h>
#include <chicken/graphics/scrollback.h>
#include <chicken/kernel/boot_info.h>
#include <chicken/kernel/ctor_probe.h>
#include <chicken/kernel/log.h>
#include <chicken/lib/string.h>
#include <chicken/memory/heap.h>
#include <chicken/memory/hhdm.h>
#include <chicken/memory/memory_map.h>
#include <chicken/memory/paging.h>
#include <chicken/memory/pmm.h>
#include <chicken/shell/command.h>

extern "C" char __text_start[], __rodata_start[], kernel_stack_guard[];

namespace chicken::shell {

using graphics::g_console;
using kernel::LogLevel;

namespace {

/* --- Private Helpers --- */

/** Prints tagged lines and keeps score. */
struct Report {
    unsigned ok = 0, warn = 0, fail = 0;

    void begin(LogLevel level) {
        ++(level == LogLevel::Ok ? ok : level == LogLevel::Warn ? warn : fail);
        g_console.write_colored(kernel::log_tag(level), kernel::log_color(level));
    }
    void line(LogLevel level, const char* text) {
        begin(level);
        g_console.write(text);
        g_console.put_char('\n');
    }
    void require(bool good, const char* name, LogLevel otherwise = LogLevel::Fail) {
        line(good ? LogLevel::Ok : otherwise, name);
    }
};

void check_input_and_time(Report& report) {
    report.require(serial_is_ready(), "COM1 serial ready");
    const keyboard_status_t keyboard = keyboard_status();
    report.line(keyboard == KEYBOARD_OK         ? LogLevel::Ok
                : keyboard == KEYBOARD_DEGRADED ? LogLevel::Warn
                                                : LogLevel::Fail,
                "PS/2 controller");
    report.require(pit_is_running() && pit_ticks() > 0, "PIT ticking");
    utc_time_t now;
    report.require(rtc_read(&now), "CMOS RTC readable", LogLevel::Warn);
    report.require(kernel::boot_info().has_boot_time, "Boot time fallback available",
                   LogLevel::Warn);
}

void check_task_state(Report& report) {
    report.require(arch::tss_loaded(), "Task register TR=0x18");
    report.require(arch::tss_ist_ready(arch::IST_DOUBLE_FAULT) &&
                       arch::idt_gate_ist(8) == arch::IST_DOUBLE_FAULT,
                   "IST1 stack for #DF");
    report.require(arch::tss_ist_ready(arch::IST_NMI) &&
                       arch::idt_gate_ist(2) == arch::IST_NMI,
                   "IST2 stack for #NMI");
}

void check_memory(Report& report) {
    report.require(memory::memory_map_count() > 0 && memory::memory_map_is_sanitized(),
                   "Memory map sanitized");
    report.require(memory::memory_map_dropped() == 0, "No memory regions dropped",
                   LogLevel::Warn);
}

void check_reclaim(Report& report) {
    const size_t kept = memory::pmm_reclaim_kept_regions();
    // Nothing above 1 MiB may still be waiting, unless it had to be kept.
    const bool done =
        memory::pmm_reclaim_ran() &&
        (kept > 0 || memory::reclaimable_bytes(memory::memory_map_data(),
                                               memory::memory_map_count()) == 0);
    report.begin(!done ? LogLevel::Fail : kept > 0 ? LogLevel::Warn : LogLevel::Ok);
    g_console.write("Bootloader memory reclaimed (");
    g_console.write_uint(memory::pmm_reclaimed_bytes() >> 10);
    g_console.write(" KiB)\n");
}

// Writes through real allocations, then accounts for every frame.
void check_heap(Report& report) {
    using namespace memory;
    const size_t free_before = pmm_stats().free_frames;
    const size_t held_before = heap_frames_held();
    HeapStats before{};
    bool good = heap_check(before);

    constexpr size_t LARGE = 100 * 1024; // forces growth
    auto* small = static_cast<uint8_t*>(kmalloc(100));
    auto* large = static_cast<uint8_t*>(kmalloc(LARGE));
    auto* aligned = static_cast<uint8_t*>(kmalloc_aligned(256, 4096));
    good = good && small != nullptr && large != nullptr && aligned != nullptr &&
           reinterpret_cast<uint64_t>(small) % HEAP_ALIGNMENT == 0 &&
           reinterpret_cast<uint64_t>(aligned) % 4096 == 0;
    if (good) {
        memset(small, 0x11, 100);
        memset(large, 0x22, LARGE);
        memset(aligned, 0x33, 256);
        good = small[99] == 0x11 && large[0] == 0x22 && large[LARGE - 1] == 0x22 &&
               aligned[255] == 0x33;
    }
    report.require(good, "Heap allocate, write, aligned allocation");

    kfree(large);
    kfree(small);
    kfree(aligned);
    HeapStats after{};
    report.require(heap_check(after) && after.used_blocks == before.used_blocks,
                   "Heap free and consistency check");
    report.require(free_before - pmm_stats().free_frames ==
                       heap_frames_held() - held_before,
                   "Heap keeps every frame it took");

    Translation found{};
    uint64_t cr3 = 0;
    asm volatile("mov %%cr3, %0" : "=r"(cr3));
    const uint64_t pml4 = cr3 & PAGE_ADDR_MASK;
    const PageTableOps& ops = kernel_page_table_ops();
    report.require(
        translate(ops, pml4, HEAP_WINDOW_BASE - PAGE_SIZE, found) ==
                PageResult::NotMapped &&
            translate(ops, pml4, HEAP_WINDOW_BASE + HEAP_WINDOW_SIZE, found) ==
                PageResult::NotMapped &&
            translate(ops, pml4,
                      HEAP_WINDOW_BASE + Heap::footprint(HEAP_WINDOW_SIZE),
                      found) == PageResult::NotMapped,
        "Heap guard pages unmapped");
}

// Takes one frame, uses it and gives it back.
bool frame_round_trip() {
    const uint64_t before = memory::pmm_stats().free_frames;
    uint64_t phys = 0;
    if (!memory::pmm_alloc_frame(phys)) {
        return false;
    }
    bool good = phys % memory::FRAME_SIZE == 0 && memory::pmm_is_allocated(phys) &&
                memory::pmm_stats().free_frames == before - 1;
    // First and last word, through the direct map.
    auto* words = static_cast<volatile uint64_t*>(memory::phys_to_virt(phys));
    const size_t last = memory::FRAME_SIZE / sizeof(uint64_t) - 1;
    const uint64_t pattern = 0xC41CCE05C41CCE05ull;
    words[0] = pattern;
    words[last] = ~pattern;
    good = good && words[0] == pattern && words[last] == ~pattern;
    good = memory::pmm_free_frame(phys) && good; // always give it back
    return good && memory::pmm_stats().free_frames == before &&
           !memory::pmm_free_frame(phys); // a double free must be refused
}

bool contiguous_round_trip() {
    constexpr size_t RUN = 4;
    const uint64_t before = memory::pmm_stats().free_frames;
    uint64_t phys = 0;
    if (!memory::pmm_alloc_contiguous(RUN, phys)) {
        return false;
    }
    bool good = phys % memory::FRAME_SIZE == 0 &&
                memory::pmm_stats().free_frames == before - RUN;
    for (size_t i = 0; i < RUN; ++i) {
        good = good && memory::pmm_is_allocated(phys + i * memory::FRAME_SIZE);
    }
    good = memory::pmm_free_contiguous(phys, RUN) && good;
    return good && memory::pmm_stats().free_frames == before;
}

// Maps, checks and unmaps one page in a throwaway PML4. CR3 is not touched, so
// the address is never used by the CPU.
bool exercise_tables(uint64_t pml4, uint64_t data) {
    using memory::PageResult;
    const memory::PageTableOps& ops = memory::kernel_page_table_ops();
    const uint64_t virt = 0x0000123456789000ull;
    memory::Translation found{};
    bool good =
        memory::map_page(ops, pml4, virt, data, memory::PAGE_WRITABLE) == PageResult::Ok &&
        memory::translate(ops, pml4, virt + 0xABC, found) == PageResult::Ok &&
        found.phys == data + 0xABC &&
        memory::update_flags(ops, pml4, virt, memory::PAGE_NO_EXECUTE) == PageResult::Ok &&
        memory::translate(ops, pml4, virt, found) == PageResult::Ok &&
        (found.flags & memory::PAGE_WRITABLE) == 0 &&
        (found.flags & memory::PAGE_NO_EXECUTE) != 0;
    // Unmap even after a failure, so that the tables are returned.
    uint64_t was = 0;
    const PageResult removed = memory::unmap_page(ops, pml4, virt, was);
    return good && removed == PageResult::Ok && was == data &&
           memory::translate(ops, pml4, virt, found) == PageResult::NotMapped;
}

bool page_table_round_trip() {
    const uint64_t before = memory::pmm_stats().free_frames;
    uint64_t pml4 = 0;
    uint64_t data = 0;
    const bool have_pml4 = memory::pmm_alloc_zeroed_frame(pml4);
    const bool have_data = memory::pmm_alloc_frame(data);
    bool good = have_pml4 && have_data && exercise_tables(pml4, data);
    if (have_data) {
        good = memory::pmm_free_frame(data) && good;
    }
    if (have_pml4) {
        good = memory::pmm_free_frame(pml4) && good;
    }
    return good && memory::pmm_stats().free_frames == before;
}

void check_frames(Report& report) {
    const bool usable = memory::pmm_ready() && memory::pmm_stats().free_frames > 0;
    report.require(usable, "PMM ready");
    report.require(usable && frame_round_trip(), "PMM frame round trip");
    report.require(usable && contiguous_round_trip(), "PMM 4-frame contiguous run");
    report.require(usable && page_table_round_trip(), "Page tables (temporary PML4)");
}

// Reads the loaded tables; changes nothing.
void check_address_space(Report& report) {
    using namespace memory;
    const PageTableOps& ops = kernel_page_table_ops();
    const kernel::BootInfo& boot = kernel::boot_info();
    uint64_t cr3 = 0;
    asm volatile("mov %%cr3, %0" : "=r"(cr3));
    const uint64_t pml4 = cr3 & PAGE_ADDR_MASK;

    const uint64_t text = reinterpret_cast<uint64_t>(__text_start);
    const uint64_t rodata = reinterpret_cast<uint64_t>(__rodata_start);
    const uint64_t alias =
        boot.hhdm_offset + boot.kernel_phys_base + (text - boot.kernel_virt_base);
    // True if the page is mapped with exactly these write and execute bits.
    const auto has = [&](uint64_t virt, uint64_t wanted) {
        Translation found{};
        return translate(ops, pml4, virt, found) == PageResult::Ok &&
               (found.flags & (PAGE_WRITABLE | PAGE_NO_EXECUTE)) == wanted;
    };
    Translation found{};
    report.require(translate(ops, pml4, 0, found) == PageResult::NotMapped,
                   "Address 0 unmapped");
    report.require(has(text, 0) && has(rodata, PAGE_NO_EXECUTE) &&
                       has(alias, PAGE_NO_EXECUTE),
                   "Kernel text and rodata read-only (W^X)");
    report.require(translate(ops, pml4, reinterpret_cast<uint64_t>(kernel_stack_guard),
                             found) == PageResult::NotMapped,
                   "Kernel stack guard page unmapped");
    constexpr uint64_t WC = PAGE_PAT | PAGE_WRITE_THROUGH;
    report.require(translate(ops, pml4, graphics::g_framebuffer.info().address,
                             found) == PageResult::Ok &&
                       (found.flags & (WC | PAGE_CACHE_DISABLE)) == WC,
                   "Framebuffer write-combining", LogLevel::Warn);
}

void check_cpu(Report& report) {
    const arch::CpuFeatures& cpu = kernel::boot_info().cpu.features;
    report.require(cpu.pae, "CPU PAE");
    report.require(cpu.nx, "CPU NX");
    report.require(cpu.apic, "CPU APIC");
    // Optional: v0.2 can drive the APIC through MMIO instead.
    report.require(cpu.x2apic, "CPU x2APIC (optional)", LogLevel::Warn);
}

void check_display(Report& report) {
    const graphics::Framebuffer& fb = graphics::g_framebuffer;
    report.begin(fb.ready() ? LogLevel::Ok : LogLevel::Fail);
    g_console.write("Framebuffer ");
    g_console.write_uint(fb.info().width);
    g_console.put_char('x');
    g_console.write_uint(fb.info().height);
    g_console.put_char('\n');
    report.require(fb.native_format(), "Native 0x00RRGGBB fast path", LogLevel::Warn);
    report.require(kernel::global_constructors_ran(), "C++ global constructors");
    report.begin(LogLevel::Ok);
    g_console.write("Scrollback ");
    g_console.write_uint(graphics::SCROLLBACK_LINES);
    g_console.write(" lines, font ");
    g_console.write_uint(graphics::FONT_WIDTH);
    g_console.put_char('x');
    g_console.write_uint(graphics::FONT_HEIGHT);
    g_console.put_char('\n');
}

} // namespace

/* --- Public API --- */

void command_selftest(const char*) {
    Report report;
    check_input_and_time(report);
    check_cpu(report);
    check_task_state(report);
    check_memory(report);
    check_reclaim(report);
    check_heap(report);
    check_address_space(report);
    check_frames(report);
    check_display(report);
    g_console.write_uint(report.ok);
    g_console.write(" ok, ");
    g_console.write_uint(report.warn);
    g_console.write(" warn, ");
    g_console.write_uint(report.fail);
    g_console.write(" fail\n");
}

} // namespace chicken::shell
