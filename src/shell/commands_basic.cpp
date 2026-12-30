/**
 * @file    src/shell/commands_basic.cpp
 * @brief   help, clear, echo and colors.
 * @usage   Registered in command_table.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/graphics/console.h>
#include <chicken/graphics/framebuffer.h>
#include <chicken/lib/string.h>
#include <chicken/shell/command.h>

namespace chicken::shell {

using graphics::g_console;
using graphics::g_framebuffer;
namespace theme = graphics::theme;

/* --- Public API --- */

void command_help(const char*) {
    for (size_t i = 0; i < command_count(); ++i) {
        const Command& command = command_at(i);
        g_console.write("  ");
        g_console.write_colored(command.name, theme::INFO);
        for (size_t pad = strlen(command.name); pad < 10; ++pad) {
            g_console.put_char(' ');
        }
        g_console.write(command.help);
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
        const char* name;
        uint32_t color;
    } swatches[] = {
        {"Background", theme::BACKGROUND}, {"Surface", theme::SURFACE},
        {"Accent", theme::ACCENT},         {"Text", theme::TEXT},
        {"Info", theme::INFO},             {"Success", theme::SUCCESS},
        {"Error", theme::ERROR}};

    for (const auto& swatch : swatches) {
        g_console.ensure_line_start();
        g_console.write(swatch.name);
        const int y = g_console.cursor_y(); // read after writing: it may scroll
        g_framebuffer.fill_rect(128, y + 1, 64, 14, swatch.color);
        g_framebuffer.draw_rect(128, y + 1, 64, 14, theme::TEXT);
        g_console.put_char('\n');
    }
}

} // namespace chicken::shell
