/**
 * @file    src/kernel/main.cpp
 * @brief   Kernel entry and initialisation order.
 * @usage   Called once from entry.asm.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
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
#include <chicken/memory/early_allocator.h>
#include <chicken/memory/hhdm.h>
#include <chicken/memory/memory_map.h>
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

void log_sanitized_map() {
    const memory::SanitizeStats& stats = memory::memory_map_sanitize_stats();
    char raw[FORMAT_BUFFER_SIZE];
    char final_count[FORMAT_BUFFER_SIZE];
    format_uint(raw, sizeof(raw), stats.raw_count, 10, 1);
    format_uint(final_count, sizeof(final_count), stats.final_count, 10, 1);
    char text[80];
    str_copy(text, sizeof(text), "Memory map sanitized (");
    const char* const parts[] = {raw, " -> ", final_count, " regions)"};
    for (const char* part : parts) {
        str_append(text, sizeof(text), part);
    }
    kernel::log_result(memory::memory_map_is_sanitized(), text);
}

void init_memory() {
    kernel::log_result(memory::memory_map_count() > 0, "Memory map parsed");
    log_sanitized_map();
    if (memory::memory_map_dropped() > 0) {
        kernel::log(LogLevel::Warn, "Memory map full: some regions were dropped");
    }
    if (!kernel::log_result(memory::early_allocator_init(), "Early allocator ready")) {
        kernel::panic_message("no usable memory for the early allocator");
    }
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
    init_memory();
    init_interrupts();
    kernel::log(LogLevel::Info, "Type 'help' to list commands");

    shell::run();
}
