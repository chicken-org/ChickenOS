/**
 * @file    include/chicken/graphics/scrollbar.h
 * @brief   Scrollbar thumb geometry.
 * @usage   Used by the console; pure, host tested.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_GRAPHICS_SCROLLBAR_H
#define CHICKEN_GRAPHICS_SCROLLBAR_H

#include <stdint.h>

namespace chicken::graphics {

constexpr int SCROLLBAR_WIDTH = 3;       /**< Track width in pixels. */
constexpr int SCROLLBAR_GAP = 1;         /**< Space between text and track. */
constexpr int SCROLLBAR_MIN_THUMB = 8;   /**< Smallest thumb height. */

/** @brief Thumb placement within the track, in pixels. Height 0 means hidden. */
struct ScrollThumb {
    int y;
    int height;
};

/**
 * @brief Place the thumb. @param viewport_rows Rows visible. @param total_lines Rows held.
 * @param view_offset Rows above the bottom. @param track_height Track pixels.
 * @return Hidden if everything fits or an argument is not positive.
 */
ScrollThumb scroll_thumb(int viewport_rows, int total_lines, int view_offset, int track_height);

} // namespace chicken::graphics

#endif /* CHICKEN_GRAPHICS_SCROLLBAR_H */
