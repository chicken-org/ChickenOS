/**
 * @file    src/kernel/main.cpp
 * @brief   Kernel entry and initialisation order.
 * @usage   Called once from entry.asm.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/cpu.h>
#include <chicken/arch/x86_64/gdt.h>
#include <chicken/arch/x86_64/idt.h>
#include <chicken/arch/x86_64/tss.h>
#include <chicken/drivers/keyboard.h>
#include <chicken/drivers/pic.h>
#include <chicken/drivers/pit.h>
#include <chicken/drivers/serial.h>
#include <chicken/graphics/console.h>
#include <chicken/graphics/framebuffer.h>
#include <chicken/kernel/assert.h>
#include <chicken/kernel/banner.h>
#include <chicken/kernel/boot_info.h>
#include <chicken/kernel/ctor_probe.h>
#include <chicken/kernel/log.h>
#include <chicken/kernel/panic.h>
#include <chicken/lib/format.h>
#include <chicken/lib/string.h>
#include <chicken/memory/bootloader_reclaim.h>
#include <chicken/memory/early_allocator.h>
#include <chicken/memory/heap.h>
#include <chicken/memory/hhdm.h>
#include <chicken/memory/kernel_address_space.h>
#include <chicken/memory/memory_map.h>
#include <chicken/memory/pmm.h>
#include <chicken/shell/shell.h>

namespace {

using namespace chicken;
using kernel::LogLevel;

/* --- Private Helpers --- */

void init_display(const kernel::BootInfo& info) {
    if (!info.has_framebuffer || !graphics::g_framebuffer.init(info.framebuffer)) {
        serial_write("[FAIL] No 32-bit linear framebuffer\n");
        cpu_halt_forever();
    }
    graphics::g_console.init();
    graphics::draw_status_bar();
}

// Logs one line built from several pieces.
template <size_t N>
void log_parts(bool good, const char* const (&parts)[N]) {
    char text[96] = "";
    for (const char* part : parts) {
        str_append(text, sizeof(text), part);
    }
    kernel::log_result(good, text);
}

/** Decimal text of a value, for log_parts(). */
struct Number {
    char text[FORMAT_BUFFER_SIZE];
    explicit Number(uint64_t value) { format_uint(text, sizeof(text), value, 10, 1); }
};

void check_memory_map() {
    const memory::SanitizeStats& stats = memory::memory_map_sanitize_stats();
    if (stats.raw_count > 0 && stats.final_count == 0) {
        kernel::log(LogLevel::Fail, "Memory map empty after sanitization");
    } else {
        kernel::log_result(stats.raw_count > 0, "Memory map parsed");
    }
    const Number raw(stats.raw_count);
    const Number final_count(stats.final_count);
    const char* const parts[] = {"Memory map sanitized (", raw.text, " -> ",
                                 final_count.text, " regions)"};
    log_parts(memory::memory_map_is_sanitized(), parts);
    if (memory::memory_map_dropped() > 0) {
        kernel::log(LogLevel::Warn, "Memory map full: some regions were dropped");
    }
}

void init_memory(const kernel::BootInfo& info) {
    check_memory_map();

    if (!memory::pmm_init()) {
        kernel::panic_message("no usable memory for the frame bitmap");
    }
    const memory::FrameStats frames = memory::pmm_stats();
    const Number free_mib(frames.free_frames * memory::FRAME_SIZE >> 20);
    const Number bitmap_kib(memory::bitmap_storage_for(frames.total_frames) >> 10);
    const char* const ready[] = {"PMM ready (", free_mib.text, " MiB free, bitmap ",
                                 bitmap_kib.text, " KiB)"};
    log_parts(true, ready);

    if (const char* error = memory::kernel_address_space_init(info)) {
        kernel::panic_message(error);
    }
    kernel::log(LogLevel::Ok, "Kernel page tables loaded (W^X, NX, WP)");

    if (!memory::early_allocator_init()) {
        kernel::panic_message("no usable memory for the early allocator");
    }
    const Number pool_kib(memory::early_allocator_total_bytes() >> 10);
    const char* const pool[] = {"Early allocator ready (", pool_kib.text, " KiB pool)"};
    log_parts(true, pool);
}

// Last user of the loader's memory: every response has been copied by now.
void reclaim_loader_memory(const kernel::BootInfo& info) {
    kernel::boot_drop_loader_responses();
    memory::ReclaimStats stats{};
    if (!memory::reclaim_bootloader_memory(info, stats)) {
        kernel::log(LogLevel::Warn,
                    "Bootloader memory kept: live structures not located");
        return;
    }
    const Number kib(stats.bytes >> 10);
    const char* const done[] = {"Bootloader memory reclaimed (", kib.text, " KiB)"};
    log_parts(true, done);
    if (stats.kept_regions > 0) {
        const Number kept(stats.kept_regions);
        const char* const parts[] = {"Kept ", kept.text,
                                     " bootloader region(s) still in use"};
        char text[96] = "";
        for (const char* part : parts) {
            str_append(text, sizeof(text), part);
        }
        kernel::log(LogLevel::Warn, text);
    }
}

void init_heap(const kernel::BootInfo& info) {
    if (const char* error = memory::heap_init(info)) {
        kernel::panic_message(error);
    }
    kernel::log(LogLevel::Ok, "Kernel heap ready");
}

void init_interrupts() {
    pic_init();
    kernel::log(LogLevel::Ok, "PIC remapped to vectors 32-47");
    pit_init();
    kernel::log(LogLevel::Ok, "PIT running at 100 Hz");
    switch (keyboard_init()) {
        case KEYBOARD_OK: kernel::log(LogLevel::Ok, "PS/2 keyboard"); break;
        case KEYBOARD_DEGRADED:
            kernel::log(LogLevel::Warn, "PS/2 keyboard: a setup step was rejected");
            break;
        case KEYBOARD_ABSENT: kernel::log(LogLevel::Fail, "No PS/2 controller"); break;
    }
    cpu_sti(); // only now is every handler in place
    kernel::log(LogLevel::Ok, "Interrupts enabled");
}

} // namespace

/* --- Public API --- */

extern "C" [[noreturn]] void kernel_main() {
    const bool serial_ok = serial_init();

    // Installed first so that even early faults reach Chicken Panic (on COM1).
    arch::gdt_init();
    arch::tss_init(); // before any IDT gate can name an IST stack
    arch::idt_init();

    kernel::BootInfo info{};
    if (!kernel::boot_read_info(info)) {
        serial_write("[FAIL] Unsupported or incomplete Limine handoff\n");
        cpu_halt_forever();
    }
    memory::set_hhdm_offset(info.hhdm_offset);
    CHICKEN_ASSERT(info.hhdm_offset != 0);
    // Before any reader: the banner already reports usable RAM.
    memory::memory_map_sanitize();

    init_display(info);
    kernel::print_banner(info);
    kernel::log_result(serial_ok, "COM1 serial");
    kernel::log(LogLevel::Ok, "GDT and IDT loaded");
    kernel::log_result(arch::tss_loaded(), "TSS (TR=0x18), IST1 #DF, IST2 #NMI");
    kernel::log(LogLevel::Ok, "Limine handoff (base revision 4)");
    kernel::log(LogLevel::Ok, "Framebuffer console");
    kernel::log_result(kernel::global_constructors_ran(), "C++ global constructors");
    init_memory(info);
    reclaim_loader_memory(info);
    init_heap(info);
    init_interrupts();
    kernel::log(LogLevel::Info, "Type 'help' to list commands");

    shell::run();
}
