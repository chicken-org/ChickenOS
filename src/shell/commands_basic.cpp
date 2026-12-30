/**
 * @file    src/shell/commands_basic.cpp
 * @brief   help, clear, echo and colors.
 * @usage   Registered in command_table.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/graphics/console.h>
#include <chicken/lib/format.h>
#include <chicken/lib/string.h>
#include <chicken/shell/command.h>

namespace chicken::shell {

using graphics::g_console;
using graphics::Color;

namespace {

/* --- Private Helpers --- */

// Fills a column: writes spaces from `used` up to `width`.
void pad(size_t used, size_t width) {
    for (; used < width; ++used) {
        g_console.put_char(' ');
    }
}

const char* category_name(Category category) {
    switch (category) {
        case Category::System: return "System";
        case Category::Console: return "Console";
        case Category::Fun: return "Fun";
        case Category::Power: break;
    }
    return "Power";
}

// help <name>: everything known about one command.
void describe(const char* name, size_t length) {
    for (size_t i = 0; i < command_count(); ++i) {
        const Command& command = command_at(i);
        if (strlen(command.name) != length || strncmp(command.name, name, length) != 0) {
            continue;
        }
        g_console.write_colored(command.name, Color::Info);
        g_console.write("  (");
        g_console.write(category_name(command.category));
        g_console.write(")\n  Usage: ");
        g_console.write(command.usage);
        g_console.write("\n  ");
        g_console.write(command.help);
        g_console.put_char('\n');
        return;
    }
    g_console.write_colored("help: no command named '", Color::Error);
    for (size_t i = 0; i < length; ++i) {
        g_console.put_char(name[i]);
    }
    g_console.write_colored("'.\n", Color::Error);
}

} // namespace

/* --- Public API --- */

void command_help(const char* args) {
    size_t asked = 0;
    while (args[asked] != '\0' && args[asked] != ' ') {
        ++asked;
    }
    if (asked > 0) {
        describe(args, asked);
        return;
    }
    size_t widest = 0;
    for (size_t i = 0; i < command_count(); ++i) {
        const size_t length = strlen(command_at(i).name);
        widest = length > widest ? length : widest;
    }
    const Category groups[] = {Category::System, Category::Console, Category::Fun,
                               Category::Power};

    for (const Category group : groups) {
        g_console.write_colored(category_name(group), Color::Accent);
        g_console.put_char('\n');
        for (size_t i = 0; i < command_count(); ++i) {
            const Command& command = command_at(i);
            if (command.category != group) {
                continue;
            }
            g_console.write("  ");
            g_console.write_colored(command.name, Color::Info);
            pad(strlen(command.name), widest + 3);
            g_console.write(command.help);
            g_console.put_char('\n');
        }
    }

    const struct {
        const char* keys;
        const char* action;
    } bindings[] = {
        {"PgUp / PgDn", "Scroll a page"},
        {"Shift+Up / Down", "Scroll a line"},
        {"Shift+Home / End", "Oldest text / live bottom"},
        {"Up / Down", "Command history"},
        {"Left / Right", "Move in the line (Ctrl: by word)"},
        {"Home / End / Del", "Edit the line"},
        {"Ctrl+A / Ctrl+E", "Start / end of line"},
        {"Ctrl+U / Ctrl+K", "Delete to start / end"},
        {"Ctrl+W", "Delete the previous word"},
        {"Tab", "Complete a command"},
        {"Ctrl+L", "New screen, scrollback kept"},
        {"Ctrl+C", "Discard the line"}};

    g_console.write_colored("Keys\n", Color::Accent);
    for (const auto& binding : bindings) {
        g_console.write("  ");
        g_console.write_colored(binding.keys, Color::Info);
        pad(strlen(binding.keys), 19);
        g_console.write(binding.action);
        g_console.put_char('\n');
    }
}

void command_clear(const char*) {
    g_console.clear();
    graphics::draw_status_bar();
}

void command_echo(const char* args) {
    g_console.write(args);
    g_console.put_char('\n');
}

void command_colors(const char*) {
    const struct {
        const char* role;
        Color color;
    } swatches[] = {
        {"Background", Color::Background}, {"Surface", Color::Surface},
        {"Accent", Color::Accent},         {"Text", Color::Text},
        {"Info", Color::Info},             {"Success", Color::Success},
        {"Error", Color::Error}};

    for (const auto& swatch : swatches) {
        char hex[FORMAT_BUFFER_SIZE];
        format_uint(hex, sizeof(hex), graphics::color_rgb(swatch.color), 16, 6);
        g_console.ensure_line_start();
        g_console.write_blocks(swatch.color, 8); // stored as cells, so it scrolls
        g_console.write("  #");
        g_console.write(hex);
        g_console.write("  ");
        g_console.write(swatch.role);
        g_console.put_char('\n');
    }
}

} // namespace chicken::shell
