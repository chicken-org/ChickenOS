/**
 * @file    src/shell/command_cluck.cpp
 * @brief   ASCII chicken with a rotating quote.
 * @usage   Registered in command_table.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/drivers/pit.h>
#include <chicken/graphics/console.h>
#include <chicken/shell/command.h>

namespace chicken::shell {

namespace {

/* --- Internal Constants --- */

const char* const CHICKEN =
    "      __//\n"
    "     /.__.\\\n"
    "     \\ \\/ /\n"
    "  '__/    \\\n"
    "   \\-      )\n"
    "    \\_____/\n"
    "_______|_|_______\n"
    "       \" \"\n";

const char* const QUOTES[] = {
    "Why did the chicken cross the bus? To reach the other peripheral.",
    "Never count your pages before they are mapped.",
    "A bird in the ring buffer is worth two on the wire.",
    "Keep calm and cluck on.",
    "The early chicken gets the IRQ.",
};

} // namespace

/* --- Public API --- */

void command_cluck(const char*) {
    const size_t count = sizeof(QUOTES) / sizeof(QUOTES[0]);
    graphics::g_console.write_colored(CHICKEN, graphics::Color::Accent);
    graphics::g_console.write_colored(QUOTES[pit_ticks() % count], graphics::Color::Info);
    graphics::g_console.put_char('\n');
}

} // namespace chicken::shell
