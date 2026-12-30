/**
 * @file    src/graphics/status_bar.cpp
 * @brief   Top bar: system name, scroll badge and uptime clock.
 * @usage   Updated only from normal kernel context.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/graphics/console.h>
#include <chicken/graphics/framebuffer.h>
#include <chicken/kernel/version.h>
#include <chicken/lib/format.h>
#include <chicken/lib/human.h>
#include <chicken/lib/string.h>

namespace chicken::graphics {

namespace {

/* --- Internal Constants --- */

constexpr int TEXT_Y = 3;
constexpr int RIGHT_CELLS = 26; // "[SCROLL -512]  9999:59:59" is 25 cells
constexpr int RIGHT_MARGIN = 8;

uint64_t shown_seconds = 0;
int shown_offset = 0;

/* --- Private Helpers --- */

int draw_text(int x, const char* text, uint32_t foreground, uint32_t background) {
    for (; *text != '\0'; ++text, x += CELL_WIDTH) {
        g_framebuffer.draw_glyph(x, TEXT_Y, *text, foreground, background);
    }
    return x;
}

int draw_number(int x, uint64_t value) {
    char buffer[FORMAT_BUFFER_SIZE];
    format_uint(buffer, sizeof(buffer), value, 10, 1);
    return draw_text(x, buffer, theme::TEXT, theme::SURFACE);
}

// Every cell of the region is overwritten, so no clearing pass can flicker.
void draw_right(uint64_t seconds, int view_offset) {
    char badge[20] = "";
    if (view_offset > 0) {
        char lines[FORMAT_BUFFER_SIZE];
        format_uint(lines, sizeof(lines), static_cast<uint64_t>(view_offset), 10, 1);
        str_copy(badge, sizeof(badge), "[SCROLL -");
        str_append(badge, sizeof(badge), lines);
        str_append(badge, sizeof(badge), "]");
    }
    char clock[HUMAN_BUFFER_SIZE];
    format_uptime(clock, sizeof(clock), seconds);

    const int badge_length = static_cast<int>(strlen(badge));
    const int used = static_cast<int>(strlen(clock)) + (badge_length ? badge_length + 2 : 0);
    int x = static_cast<int>(g_framebuffer.info().width) - RIGHT_MARGIN -
            RIGHT_CELLS * CELL_WIDTH;
    for (int i = used; i < RIGHT_CELLS; ++i) {
        x = draw_text(x, " ", theme::TEXT, theme::SURFACE);
    }
    if (badge_length) {
        x = draw_text(x, badge, theme::SURFACE, theme::ACCENT);
        x = draw_text(x, "  ", theme::TEXT, theme::SURFACE);
    }
    draw_text(x, clock, theme::TEXT, theme::SURFACE);
}

} // namespace

/* --- Public API --- */

void draw_status_bar() {
    const FramebufferInfo& info = g_framebuffer.info();
    const int width = static_cast<int>(info.width);

    g_framebuffer.fill_rect(0, 0, width, STATUS_BAR_HEIGHT, theme::SURFACE);
    g_framebuffer.fill_rect(0, STATUS_BAR_HEIGHT - 2, width, 2, theme::ACCENT);

    int x = draw_text(8, "ChickenOS v" CHICKEN_VERSION, theme::ACCENT, theme::SURFACE);
    x = draw_text(x, " | " CHICKEN_ARCH " | ", theme::TEXT, theme::SURFACE);
    x = draw_number(x, info.width);
    x = draw_text(x, "x", theme::TEXT, theme::SURFACE);
    x = draw_number(x, info.height);
    x = draw_text(x, "x", theme::TEXT, theme::SURFACE);
    draw_number(x, info.bpp);
    draw_right(shown_seconds, shown_offset);
}

void status_bar_update(uint64_t uptime_seconds, int view_offset) {
    if (uptime_seconds == shown_seconds && view_offset == shown_offset) {
        return;
    }
    shown_seconds = uptime_seconds;
    shown_offset = view_offset;
    draw_right(uptime_seconds, view_offset);
}

} // namespace chicken::graphics
