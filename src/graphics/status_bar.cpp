/**
 * @file    src/graphics/status_bar.cpp
 * @brief   Top status bar.
 * @usage   Drawn at boot and after the clear command.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/graphics/console.h>
#include <chicken/graphics/font.h>
#include <chicken/graphics/framebuffer.h>
#include <chicken/kernel/version.h>
#include <chicken/lib/format.h>

namespace chicken::graphics {

namespace {

/* --- Private Helpers --- */

int draw_text(int x, int y, const char* text, uint32_t color) {
    for (; *text != '\0'; ++text, x += CELL_WIDTH) {
        const uint8_t* glyph = font_glyph(*text);
        for (int gy = 0; gy < FONT_HEIGHT; ++gy) {
            for (int gx = 0; gx < FONT_WIDTH; ++gx) {
                if (glyph[gy] & (1u << gx)) {
                    g_framebuffer.fill_rect(x + gx, y + gy * 2, 1, 2, color);
                }
            }
        }
    }
    return x;
}

int draw_number(int x, int y, uint64_t value) {
    char buffer[FORMAT_BUFFER_SIZE];
    format_uint(buffer, sizeof(buffer), value, 10, 1);
    return draw_text(x, y, buffer, theme::TEXT);
}

} // namespace

/* --- Public API --- */

void draw_status_bar() {
    const FramebufferInfo& info = g_framebuffer.info();
    const int width = static_cast<int>(info.width);

    g_framebuffer.fill_rect(0, 0, width, STATUS_BAR_HEIGHT, theme::SURFACE);
    g_framebuffer.fill_rect(0, STATUS_BAR_HEIGHT - 2, width, 2, theme::ACCENT);

    int x = draw_text(8, 3, "ChickenOS v" CHICKEN_VERSION, theme::ACCENT);
    x = draw_text(x, 3, " | " CHICKEN_ARCH " | ", theme::TEXT);
    x = draw_number(x, 3, info.width);
    x = draw_text(x, 3, "x", theme::TEXT);
    x = draw_number(x, 3, info.height);
    x = draw_text(x, 3, "x", theme::TEXT);
    draw_number(x, 3, info.bpp);
}

} // namespace chicken::graphics
