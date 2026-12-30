/**
 * @file    src/shell/commands_power.cpp
 * @brief   panic, reboot and halt.
 * @usage   Registered in command_table.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/arch/x86_64/cpu.h>
#include <chicken/drivers/port_io.h>
#include <chicken/graphics/console.h>
#include <chicken/shell/command.h>

namespace chicken::shell {

/* --- Public API --- */

void command_panic(const char*) {
    // Inline assembly: a C++ division by zero is undefined and may be removed.
    // Asking for the frame address makes GCC build a stack frame even in this
    // leaf function, so the backtrace does not skip our caller.
    __asm__ volatile("xorl %%edx, %%edx; movl $1, %%eax; xorl %%ecx, %%ecx; divl %%ecx"
                     :: "r"(__builtin_frame_address(0)) : "eax", "ecx", "edx");
}

void command_reboot(const char*) {
    cpu_cli();
    // Wait (bounded) for the 8042 input buffer, then pulse the CPU reset line.
    for (int i = 0; i < 100000 && (inb(0x64) & 0x02); ++i) {
        io_wait();
    }
    outb(0x64, 0xFE);
    for (int i = 0; i < 100000; ++i) {
        io_wait();
    }
    // Fallback: with an empty IDT the next exception triple-faults and resets.
    const struct __attribute__((packed)) {
        uint16_t limit;
        uint64_t base;
    } empty_idt{0, 0};
    __asm__ volatile("lidt %0; int3" : : "m"(empty_idt));
    cpu_halt_forever();
}

void command_halt(const char*) {
    graphics::g_console.write_colored("System halted. It is safe to power off.\n",
                                      graphics::Color::Success);
    cpu_halt_forever();
}

} // namespace chicken::shell
