/**
 * @file    src/shell/commands_keytest.cpp
 * @brief   keytest: show what the keyboard driver reports.
 * @usage   Registered in command_table.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/graphics/console.h>
#include <chicken/lib/string.h>
#include <chicken/shell/command.h>
#include <chicken/shell/line_editor.h>

namespace chicken::shell {

using graphics::g_console;

namespace {

/* --- Private Helpers --- */

void report(const KeyEvent& key) {
    const char* name = key_type_name(key.type);
    g_console.write_colored(name, graphics::Color::Info);
    for (size_t i = strlen(name); i < 15; ++i) {
        g_console.put_char(' ');
    }
    if (key.ascii >= ' ' && key.ascii <= '~') {
        g_console.put_char('\'');
        g_console.put_char(key.ascii);
        g_console.write("' ");
    } else {
        g_console.write("    ");
    }
    if (key.modifiers & KEY_MOD_SHIFT) {
        g_console.write(" SHIFT");
    }
    if (key.modifiers & KEY_MOD_CTRL) {
        g_console.write(" CTRL");
    }
    if (key.modifiers & KEY_MOD_ALT) {
        g_console.write(" ALT");
    }
    g_console.put_char('\n');
}

} // namespace

/* --- Public API --- */

void command_keytest(const char*) {
    g_console.write("Press keys. Esc or Ctrl+C ends.\n");
    for (;;) {
        const KeyEvent key = wait_for_key();
        report(key);
        const bool ctrl_c = (key.modifiers & KEY_MOD_CTRL) != 0 &&
                            (key.modifiers & KEY_MOD_ALT) == 0 && key.type == KEY_CHAR &&
                            (key.ascii | 0x20) == 'c';
        if (key.type == KEY_ESC || ctrl_c) {
            return;
        }
    }
}

} // namespace chicken::shell
