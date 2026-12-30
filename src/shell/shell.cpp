/**
 * @file    src/shell/shell.cpp
 * @brief   Prompt loop and command dispatch.
 * @usage   Runs for the lifetime of the kernel.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/graphics/console.h>
#include <chicken/lib/string.h>
#include <chicken/shell/command.h>
#include <chicken/shell/line_editor.h>
#include <chicken/shell/shell.h>

namespace chicken::shell {

namespace {

/* --- Private Helpers --- */

const char* skip_spaces(const char* text) {
    while (*text == ' ') {
        ++text;
    }
    return text;
}

void dispatch(const char* line) {
    const char* name = skip_spaces(line);
    size_t length = 0;
    while (name[length] != '\0' && name[length] != ' ') {
        ++length;
    }
    if (length == 0) {
        return;
    }
    for (size_t i = 0; i < command_count(); ++i) {
        const Command& command = command_at(i);
        if (strlen(command.name) == length && strncmp(command.name, name, length) == 0) {
            command.handler(skip_spaces(name + length));
            return;
        }
    }
    using graphics::g_console;
    g_console.write_colored("chicken: unknown command '", graphics::Color::Error);
    for (size_t i = 0; i < length; ++i) {
        g_console.put_char(name[i]);
    }
    g_console.write_colored("'. Type 'help'.\n", graphics::Color::Error);
}

} // namespace

/* --- Public API --- */

void run() {
    static LineBuffer line;
    for (;;) {
        if (read_line(line)) {
            dispatch(line.text());
        }
    }
}

} // namespace chicken::shell
