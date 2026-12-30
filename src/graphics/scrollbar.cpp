/**
 * @file    src/graphics/scrollbar.cpp
 * @brief   Proportional thumb size and position.
 * @usage   Pure logic, covered by host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/graphics/scrollbar.h>

namespace chicken::graphics {

/* --- Public API --- */

ScrollThumb scroll_thumb(int viewport_rows, int total_lines, int view_offset,
                         int track_height) {
    if (viewport_rows <= 0 || track_height <= 0 || total_lines <= viewport_rows) {
        return {0, 0};
    }
    int64_t height = static_cast<int64_t>(track_height) * viewport_rows / total_lines;
    if (height < SCROLLBAR_MIN_THUMB) {
        height = SCROLLBAR_MIN_THUMB;
    }
    if (height > track_height) {
        height = track_height;
    }
    const int64_t hidden = total_lines - viewport_rows;
    int64_t offset = view_offset < 0 ? 0 : view_offset;
    offset = offset > hidden ? hidden : offset;
    // Offset 0 is the bottom of the track; the oldest text is the top.
    const int64_t y = (track_height - height) * (hidden - offset) / hidden;
    return {static_cast<int>(y), static_cast<int>(height)};
}

} // namespace chicken::graphics
