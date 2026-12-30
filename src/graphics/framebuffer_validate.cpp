/**
 * @file    src/graphics/framebuffer_validate.cpp
 * @brief   Overflow-safe checks on a boot-provided video mode.
 * @usage   Used by the boot adapter, Framebuffer::init and host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/graphics/framebuffer.h>

namespace chicken::graphics {

/* --- Public API --- */

bool framebuffer_is_valid(const FramebufferInfo& info) {
    if (info.address == 0 || (info.address & 3) != 0 || info.memory_model != 1 ||
        info.bpp != 32) {
        return false;
    }
    if (info.width == 0 || info.height == 0 || info.width > MAX_FRAMEBUFFER_DIMENSION ||
        info.height > MAX_FRAMEBUFFER_DIMENSION) {
        return false;
    }
    if (info.pitch % 4 != 0 || info.pitch < info.width * 4 ||
        info.pitch > UINT64_MAX / info.height ||
        info.pitch * info.height > UINT64_MAX - info.address) {
        return false;
    }
    // Shifts above 24 would push an 8-bit channel out of a 32-bit pixel.
    return info.red_size == 8 && info.green_size == 8 && info.blue_size == 8 &&
           info.red_shift <= 24 && info.green_shift <= 24 && info.blue_shift <= 24;
}

} // namespace chicken::graphics
