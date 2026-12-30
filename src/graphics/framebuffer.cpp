/**
 * @file    src/graphics/framebuffer.cpp
 * @brief   Framebuffer setup, pixel access and block operations.
 * @usage   Line and outline drawing live in draw.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/graphics/framebuffer.h>
#include <chicken/lib/string.h>

namespace chicken::graphics {

Framebuffer g_framebuffer;

/* --- Private Helpers --- */

uint32_t Framebuffer::pack(uint32_t color) const {
    return (((color >> 16) & 0xFF) << m_info.red_shift) |
           (((color >> 8) & 0xFF) << m_info.green_shift) |
           ((color & 0xFF) << m_info.blue_shift);
}

uint32_t* Framebuffer::row(int y) const {
    // Pitch can exceed width * 4, so rows are located in bytes.
    return reinterpret_cast<uint32_t*>(m_info.address +
                                       static_cast<uint64_t>(y) * m_info.pitch);
}

/* --- Public API --- */

bool Framebuffer::init(const FramebufferInfo& info) {
    m_ready = framebuffer_is_valid(info);
    if (m_ready) {
        m_info = info;
    }
    return m_ready;
}

void Framebuffer::put_pixel(int x, int y, uint32_t color) {
    if (!m_ready || x < 0 || y < 0 || x >= static_cast<int>(m_info.width) ||
        y >= static_cast<int>(m_info.height)) {
        return;
    }
    row(y)[x] = pack(color);
}

void Framebuffer::fill_rect(int x, int y, int width, int height, uint32_t color) {
    if (!m_ready) {
        return;
    }
    const int max_x = static_cast<int>(m_info.width);
    const int max_y = static_cast<int>(m_info.height);
    // 64-bit sums: x + width could overflow int.
    const int left = x < 0 ? 0 : x;
    const int top = y < 0 ? 0 : y;
    const int64_t far_x = static_cast<int64_t>(x) + width;
    const int64_t far_y = static_cast<int64_t>(y) + height;
    const int right = far_x > max_x ? max_x : static_cast<int>(far_x);
    const int bottom = far_y > max_y ? max_y : static_cast<int>(far_y);
    const uint32_t value = pack(color);

    for (int py = top; py < bottom; ++py) {
        uint32_t* line = row(py);
        for (int px = left; px < right; ++px) {
            line[px] = value;
        }
    }
}

void Framebuffer::blit(int x, int y, int width, int height,
                       const uint32_t* pixels, int stride) {
    if (!m_ready || pixels == nullptr || width <= 0 || height <= 0 || stride < width) {
        return;
    }
    // Clip the source window once, so huge sizes do not mean huge loops.
    const int64_t screen_w = static_cast<int64_t>(m_info.width);
    const int64_t screen_h = static_cast<int64_t>(m_info.height);
    const int64_t first_x = x < 0 ? -static_cast<int64_t>(x) : 0;
    const int64_t first_y = y < 0 ? -static_cast<int64_t>(y) : 0;
    const int64_t end_x = width < screen_w - x ? width : screen_w - x;
    const int64_t end_y = height < screen_h - y ? height : screen_h - y;

    // Source pixels are 0x00RRGGBB, so a matching mode needs no conversion.
    const bool native = m_info.red_shift == 16 && m_info.green_shift == 8 &&
                        m_info.blue_shift == 0;

    for (int64_t dy = first_y; dy < end_y; ++dy) {
        const uint32_t* source = pixels + dy * stride;
        uint32_t* line = row(static_cast<int>(y + dy));
        if (native && end_x > first_x) {
            memcpy(line + (x + first_x), source + first_x,
                   static_cast<size_t>(end_x - first_x) * sizeof(uint32_t));
            continue;
        }
        for (int64_t dx = first_x; dx < end_x; ++dx) {
            line[x + dx] = pack(source[dx]);
        }
    }
}

void Framebuffer::scroll_up(int top, int amount, uint32_t color) {
    const int height = static_cast<int>(m_info.height);
    if (!m_ready || top < 0 || top >= height || amount <= 0 || amount >= height - top) {
        return;
    }
    // Source and destination overlap, hence memmove.
    memmove(row(top), row(top + amount),
            static_cast<size_t>(height - top - amount) * m_info.pitch);
    fill_rect(0, height - amount, static_cast<int>(m_info.width), amount, color);
}

} // namespace chicken::graphics
