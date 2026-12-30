/**
 * @file    src/graphics/glyph.cpp
 * @brief   Shared 8x16 character renderer.
 * @usage   Used by the console and the status bar.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/graphics/font.h>
#include <chicken/graphics/framebuffer.h>

namespace chicken::graphics {

/* --- Public API --- */

void Framebuffer::draw_glyph(int x, int y, char c, uint32_t foreground,
                             uint32_t background) {
    constexpr int ROW_SCALE = 2; // 8x8 font doubled vertically
    if (!m_ready || x < 0 || y < 0 ||
        x > static_cast<int>(m_info.width) - FONT_WIDTH ||
        y > static_cast<int>(m_info.height) - FONT_HEIGHT * ROW_SCALE) {
        return;
    }
    const uint8_t* glyph = font_glyph(c);
    const uint32_t on = pack(foreground);
    const uint32_t off = pack(background);

    for (int line = 0; line < FONT_HEIGHT * ROW_SCALE; ++line) {
        const uint8_t bits = glyph[line / ROW_SCALE];
        uint32_t* pixel = row(y + line) + x;
        for (int column = 0; column < FONT_WIDTH; ++column) {
            pixel[column] = (bits & (1u << column)) ? on : off;
        }
    }
}

} // namespace chicken::graphics
