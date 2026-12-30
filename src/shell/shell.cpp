/**
 * @file    src/shell/shell.cpp
 * @brief   Prompt loop and command dispatch.
 * @usage   Runs for the lifetime of the kernel.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/graphics/console.h>
#include <chicken/lib/string.h>
#include <chicken/shell/command.h>
#include <chicken/shell/line_editor.h>
#include <chicken/shell/shell.h>

namespace chicken::shell {

namespace {

/* --- Internal Constants --- */

constexpr size_t LINE_CAPACITY = 256;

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
    graphics::g_console.write_colored("Unknown command. Try 'help'.\n",
                                      graphics::theme::ERROR);
}

} // namespace

/* --- Public API --- */

void run() {
    char line[LINE_CAPACITY];
    for (;;) {
        graphics::g_console.ensure_line_start();
        graphics::g_console.write_colored("chicken@os:~$ ", graphics::theme::ACCENT);
        read_line(line, sizeof(line));
        dispatch(line);
    }
}

} // namespace chicken::shell
