/**
 * @file    include/chicken/graphics/framebuffer.h
 * @brief   32-bit linear framebuffer and drawing primitives.
 * @usage   Base layer for the console today and the GUI later.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#ifndef CHICKEN_GRAPHICS_FRAMEBUFFER_H
#define CHICKEN_GRAPHICS_FRAMEBUFFER_H

#include <stdint.h>

namespace chicken::graphics {

/** @brief Mode description as reported by the boot loader. */
struct FramebufferInfo {
    uint64_t address; /**< Physical address of the first pixel. */
    uint32_t pitch;   /**< Bytes per scanline. */
    uint32_t width;   /**< Pixels. */
    uint32_t height;  /**< Pixels. */
    uint8_t bpp;      /**< Bits per pixel. */
    uint8_t type;     /**< 1 = direct RGB. */
    uint8_t red_shift, green_shift, blue_shift; /**< Channel bit positions. */
};

/** @brief Clipped drawing on the active framebuffer. Colours are 0x00RRGGBB. */
class Framebuffer {
public:
    /** @brief Adopt a boot mode. @param info Mode. @return false unless it is usable 32-bit RGB. */
    bool init(const FramebufferInfo& info);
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
