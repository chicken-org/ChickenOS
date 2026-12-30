/**
 * @file    include/chicken/graphics/font.h
 * @brief   Spleen 8x16 bitmap font for printable ASCII.
 * @usage   Read by the framebuffer text renderer.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_GRAPHICS_FONT_H
#define CHICKEN_GRAPHICS_FONT_H

#include <stdint.h>

namespace chicken::graphics {

constexpr int FONT_WIDTH = 8;   /**< Glyph width in pixels. */
constexpr int FONT_HEIGHT = 16; /**< Glyph height in pixels. */
constexpr char FONT_FIRST = 32; /**< First glyph (space). */
constexpr char FONT_LAST = 126; /**< Last glyph (tilde). */

/** @brief Look up a glyph. @param c Character; others map to '?'. @return 16 rows; bit 7 is the leftmost pixel, as in BDF. */
const uint8_t* font_glyph(char c);

} // namespace chicken::graphics

#endif /* CHICKEN_GRAPHICS_FONT_H */
