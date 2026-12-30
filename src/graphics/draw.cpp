/**
 * @file    src/graphics/draw.cpp
 * @brief   Line and rectangle outline primitives.
 * @usage   Built on Framebuffer::put_pixel and fill_rect.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/graphics/framebuffer.h>

namespace chicken::graphics {

/* --- Public API --- */

void Framebuffer::draw_rect(int x, int y, int width, int height, uint32_t color) {
    if (width <= 0 || height <= 0) {
        return;
    }
    fill_rect(x, y, width, 1, color);
    fill_rect(x, y + height - 1, width, 1, color);
    fill_rect(x, y, 1, height, color);
    fill_rect(x + width - 1, y, 1, height, color);
}

void Framebuffer::draw_line(int x0, int y0, int x1, int y1, uint32_t color) {
    // Bresenham: integer only, works in every octant.
    const int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    const int dy = y1 > y0 ? y0 - y1 : y1 - y0;
    const int step_x = x0 < x1 ? 1 : -1;
    const int step_y = y0 < y1 ? 1 : -1;
    int error = dx + dy;

    for (;;) {
        put_pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) {
            return;
        }
        const int doubled = 2 * error;
        if (doubled >= dy) {
            error += dy;
            x0 += step_x;
        }
        if (doubled <= dx) {
            error += dx;
            y0 += step_y;
        }
    }
}

} // namespace chicken::graphics
