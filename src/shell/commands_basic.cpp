/**
 * @file    src/shell/commands_basic.cpp
 * @brief   help, clear, echo and colors.
 * @usage   Registered in command_table.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/graphics/console.h>
#include <chicken/lib/string.h>
#include <chicken/shell/command.h>

namespace chicken::shell {

using graphics::g_console;
using graphics::Color;

/* --- Public API --- */

void command_help(const char*) {
    for (size_t i = 0; i < command_count(); ++i) {
        const Command& command = command_at(i);
        g_console.write("  ");
        g_console.write_colored(command.name, Color::Info);
        for (size_t pad = strlen(command.name); pad < 10; ++pad) {
            g_console.put_char(' ');
        }
        g_console.write(command.help);
        g_console.put_char('\n');
    }
    g_console.write_colored(
        "Keys: PgUp/PgDn page, Shift+Up/Down line, Shift+Home/End top/bottom\n"
        "      Up/Down history, Left/Right/Home/End/Del edit, Tab complete\n"
        "      Ctrl+L new screen (scrollback kept; 'clear' erases it), Ctrl+C cancel\n",
        Color::Accent);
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
        const char* name;
        Color color;
    } swatches[] = {
        {"Background", Color::Background}, {"Surface", Color::Surface},
        {"Accent", Color::Accent},         {"Text", Color::Text},
        {"Info", Color::Info},             {"Success", Color::Success},
        {"Error", Color::Error}};

    for (const auto& swatch : swatches) {
        g_console.ensure_line_start();
        g_console.write(swatch.name);
        for (size_t pad = strlen(swatch.name); pad < 14; ++pad) {
            g_console.put_char(' ');
        }
        g_console.write_blocks(swatch.color, 8); // stored as cells, so it scrolls
        g_console.put_char('\n');
    }
}

} // namespace chicken::shell
