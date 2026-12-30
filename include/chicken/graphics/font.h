/**
 * @file    include/chicken/graphics/font.h
 * @brief   8x8 bitmap font for printable ASCII.
 * @usage   Read by the framebuffer text renderer.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#ifndef CHICKEN_GRAPHICS_FONT_H
#define CHICKEN_GRAPHICS_FONT_H

#include <stdint.h>

namespace chicken::graphics {

constexpr int FONT_WIDTH = 8;   /**< Glyph width in pixels. */
constexpr int FONT_HEIGHT = 8;  /**< Glyph rows stored. */
constexpr char FONT_FIRST = 32; /**< First glyph (space). */
constexpr char FONT_LAST = 126; /**< Last glyph (tilde). */

/** @brief Look up a glyph. @param c Character; others map to '?'. @return 8 rows, bit 0 leftmost. */
const uint8_t* font_glyph(char c);

} // namespace chicken::graphics

#endif /* CHICKEN_GRAPHICS_FONT_H */
