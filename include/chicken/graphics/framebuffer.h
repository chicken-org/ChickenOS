/**
 * @file    include/chicken/graphics/framebuffer.h
 * @brief   32-bit linear framebuffer and drawing primitives.
 * @usage   Base layer for the console today and the GUI later.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_GRAPHICS_FRAMEBUFFER_H
#define CHICKEN_GRAPHICS_FRAMEBUFFER_H

#include <stdint.h>

namespace chicken::graphics {

/** @brief Mode description as reported by the boot loader. */
struct FramebufferInfo {
    uint64_t address;     /**< Virtual address of the first pixel. */
    uint64_t pitch;       /**< Bytes per scanline. */
    uint64_t width;       /**< Pixels. */
    uint64_t height;      /**< Pixels. */
    uint16_t bpp;         /**< Bits per pixel. */
    uint8_t memory_model; /**< 1 = direct RGB. */
    uint8_t red_size, red_shift;     /**< Red channel width and position. */
    uint8_t green_size, green_shift; /**< Green channel width and position. */
    uint8_t blue_size, blue_shift;   /**< Blue channel width and position. */
};

/** @brief Largest width or height accepted; keeps int coordinates safe. */
constexpr uint64_t MAX_FRAMEBUFFER_DIMENSION = 16384;

/** @brief Check a mode for safe use. @param info Mode. @return true for sane 32-bit RGB. */
bool framebuffer_is_valid(const FramebufferInfo& info);

/** @brief Clipped drawing on the active framebuffer. Colours are 0x00RRGGBB. */
class Framebuffer {
public:
    /** @brief Adopt a boot mode. @param info Mode. @return false unless it is usable 32-bit RGB. */
    bool init(const FramebufferInfo& info);
    /** @brief @return true if the mode is 0x00RRGGBB, so blits can copy rows. */
    bool native_format() const {
        return m_info.red_shift == 16 && m_info.green_shift == 8 && m_info.blue_shift == 0;
    }
    /** @brief @return true after a successful init(). */
    bool ready() const { return m_ready; }
    /** @brief @return The active mode. */
    const FramebufferInfo& info() const { return m_info; }
    /** @brief Set one pixel. @param x Column. @param y Row. @param color RGB. */
    void put_pixel(int x, int y, uint32_t color);
    /** @brief Fill a rectangle. @param x Left. @param y Top. @param width Width. @param height Height. @param color RGB. */
    void fill_rect(int x, int y, int width, int height, uint32_t color);
    /** @brief Outline a rectangle. @param x Left. @param y Top. @param width Width. @param height Height. @param color RGB. */
    void draw_rect(int x, int y, int width, int height, uint32_t color);
    /** @brief Draw a line. @param x0 Start x. @param y0 Start y. @param x1 End x. @param y1 End y. @param color RGB. */
    void draw_line(int x0, int y0, int x1, int y1, uint32_t color);
    /** @brief Copy an RGB image. @param x Left. @param y Top. @param width Width. @param height Height. @param pixels Source. @param stride Source pixels per row. */
    void blit(int x, int y, int width, int height, const uint32_t* pixels, int stride);
    /** @brief Draw an 8x16 character cell. @param x Left. @param y Top. @param c Character. @param foreground RGB. @param background RGB. */
    void draw_glyph(int x, int y, char c, uint32_t foreground, uint32_t background);
    /** @brief Move rows below top upwards. @param top First row of the region. @param amount Rows to scroll. @param color Fill for the exposed rows. */
    void scroll_up(int top, int amount, uint32_t color);

private:
    uint32_t pack(uint32_t color) const;
    uint32_t* row(int y) const;

    FramebufferInfo m_info{};
    bool m_ready = false;
};

/** @brief The single system framebuffer. */
extern Framebuffer g_framebuffer;

} // namespace chicken::graphics

#endif /* CHICKEN_GRAPHICS_FRAMEBUFFER_H */
