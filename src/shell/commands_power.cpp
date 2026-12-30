/**
 * @file    src/shell/commands_power.cpp
 * @brief   panic, reboot and halt.
 * @usage   Registered in command_table.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/cpu.h>
#include <chicken/drivers/ps2.h>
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
    ps2_pulse_reset();
    cpu_triple_fault(); // reached only if the reset pulse did nothing
}

void command_halt(const char*) {
    graphics::g_console.write_colored("System halted. It is safe to power off.\n",
                                      graphics::Color::Success);
    cpu_halt_forever();
}

} // namespace chicken::shell
