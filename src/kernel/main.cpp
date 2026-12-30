/**
 * @file    src/kernel/main.cpp
 * @brief   Kernel entry and initialisation order.
 * @usage   Called once from long_mode.asm.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/arch/x86_64/cpu.h>
#include <chicken/arch/x86_64/gdt.h>
#include <chicken/arch/x86_64/idt.h>
#include <chicken/drivers/keyboard.h>
#include <chicken/drivers/pic.h>
#include <chicken/drivers/pit.h>
#include <chicken/drivers/serial.h>
#include <chicken/graphics/console.h>
#include <chicken/graphics/framebuffer.h>
#include <chicken/kernel/banner.h>
#include <chicken/kernel/log.h>
#include <chicken/kernel/multiboot2.h>
#include <chicken/kernel/panic.h>
#include <chicken/memory/early_allocator.h>
#include <chicken/memory/memory_map.h>
#include <chicken/shell/shell.h>

extern "C" char __kernel_end[];

namespace {

using namespace chicken;
using kernel::LogLevel;

/* --- Private Helpers --- */

// Proves that .init_array ran: the flag is only set by a real constructor.
struct ConstructorProbe {
    volatile bool ran = false;
    __attribute__((noinline)) ConstructorProbe() { ran = true; }
};
ConstructorProbe constructor_probe;

void init_display(const kernel::BootInfo& info) {
    if (!info.has_framebuffer || !graphics::g_framebuffer.init(info.framebuffer)) {
        serial_write("[FAIL] No 32-bit linear framebuffer\n");
        cpu_halt_forever();
    }
    graphics::g_console.init();
    graphics::draw_status_bar();
}

void init_memory(const kernel::BootInfo& info) {
    const auto kernel_end = reinterpret_cast<uint64_t>(__kernel_end);
    // GRUB may place its boot data after the kernel; never allocate over it.
    const uint64_t first_free = info.info_end > kernel_end ? info.info_end : kernel_end;

    kernel::log_result(memory::memory_map_count() > 0, "Memory map parsed");
    if (!kernel::log_result(memory::early_allocator_init(first_free),
                            "Early allocator ready")) {
        kernel::panic_message("no usable memory for the early allocator");
    }
}

void init_interrupts() {
    arch::gdt_init();
    kernel::log(LogLevel::Ok, "GDT loaded");
    arch::idt_init();
    kernel::log(LogLevel::Ok, "IDT loaded");
    pic_init();
    kernel::log(LogLevel::Ok, "PIC remapped to vectors 32-47");
    pit_init();
    kernel::log(LogLevel::Ok, "PIT running at 100 Hz");
    if (!kernel::log_result(keyboard_init(), "PS/2 keyboard")) {
        kernel::panic_message("PS/2 keyboard initialisation failed");
    }
    cpu_sti(); // only now is every handler in place
    kernel::log(LogLevel::Ok, "Interrupts enabled");
}

} // namespace

/* --- Public API --- */

extern "C" [[noreturn]] void kernel_main(uint32_t magic, uint64_t mbi_address) {
    const bool serial_ok = serial_init();

    kernel::BootInfo info;
    if (!kernel::multiboot2_parse(magic, mbi_address, info)) {
        serial_write("[FAIL] Invalid Multiboot2 handoff\n");
        cpu_halt_forever();
    }

    init_display(info);
    kernel::print_banner();
    kernel::log_result(serial_ok, "COM1 serial");
    kernel::log(LogLevel::Ok, "Multiboot2 handoff");
    kernel::log(LogLevel::Ok, "Framebuffer console");
    kernel::log_result(constructor_probe.ran, "C++ global constructors");
    init_memory(info);
    init_interrupts();
    kernel::log(LogLevel::Info, "Type 'help' to list commands");

    shell::run();
}
