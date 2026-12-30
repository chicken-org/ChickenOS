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
    const uint64_t size = static_cast<uint64_t>(info.pitch) * info.height;
    m_ready = info.type == 1 && info.bpp == 32 && info.width > 0 &&
              info.height > 0 && info.pitch >= info.width * 4ULL &&
              info.address + size <= 0x100000000ULL; // inside the identity map
    m_info = info;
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
    const int left = x < 0 ? 0 : x;
    const int top = y < 0 ? 0 : y;
    const int right = x + width > max_x ? max_x : x + width;
    const int bottom = y + height > max_y ? max_y : y + height;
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
    for (int dy = 0; dy < height; ++dy) {
        for (int dx = 0; dx < width; ++dx) {
            put_pixel(x + dx, y + dy, pixels[dy * stride + dx]);
        }
    }
}

void Framebuffer::scroll_up(int top, int amount, uint32_t color) {
    const int height = static_cast<int>(m_info.height);
    if (!m_ready || top < 0 || amount <= 0 || top + amount >= height) {
        return;
    }
    // Source and destination overlap, hence memmove.
    memmove(row(top), row(top + amount),
            static_cast<size_t>(height - top - amount) * m_info.pitch);
    fill_rect(0, height - amount, static_cast<int>(m_info.width), amount, color);
}

} // namespace chicken::graphics
