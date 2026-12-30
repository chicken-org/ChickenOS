/**
 * @file    src/shell/commands_log.cpp
 * @brief   dmesg.
 * @usage   Registered in command_table.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/graphics/console.h>
#include <chicken/kernel/log.h>
#include <chicken/kernel/log_buffer.h>
#include <chicken/shell/command.h>

namespace chicken::shell {

using graphics::g_console;

namespace {

/* --- Internal Constants --- */

constexpr size_t LINE_CHUNK = 128;

/* --- Private Helpers --- */

// Numbers the line and colours its tag. A line cut off by the ring has none.
void print_line(unsigned number, const char* text) {
    g_console.write_uint(number, 10, 2);
    g_console.put_char(' ');
    kernel::LogLevel level;
    const size_t tag = kernel::log_tag_match(text, level);
    if (tag != 0) {
        g_console.write_colored(kernel::log_tag(level), kernel::log_color(level));
    }
    g_console.write(text + tag);
}

} // namespace

/* --- Public API --- */

void command_dmesg(const char*) {
    char chunk[LINE_CHUNK + 1];
    size_t length = 0;
    unsigned number = 0;
    bool line_start = true;
    const size_t size = kernel::log_buffer_size();

    for (size_t i = 0; i < size; ++i) {
        chunk[length++] = kernel::log_buffer_at(i);
        if (chunk[length - 1] != '\n' && length < LINE_CHUNK && i + 1 < size) {
            continue;
        }
        chunk[length] = '\0';
        if (line_start) {
            print_line(++number, chunk);
        } else {
            g_console.write(chunk); // rest of a long line
        }
        line_start = chunk[length - 1] == '\n';
        length = 0;
    }
}

} // namespace chicken::shell
