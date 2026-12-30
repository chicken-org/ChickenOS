/**
 * @file    src/shell/commands_history.cpp
 * @brief   history.
 * @usage   Registered in command_table.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/graphics/console.h>
#include <chicken/shell/command.h>
#include <chicken/shell/history.h>

namespace chicken::shell {

/* --- Public API --- */

void command_history(const char*) {
    for (size_t i = 0; i < g_history.count(); ++i) {
        graphics::g_console.write_uint(i + 1, 10, 2);
        graphics::g_console.write("  ");
        graphics::g_console.write(g_history.entry(i));
        graphics::g_console.put_char('\n');
    }
}

} // namespace chicken::shell
