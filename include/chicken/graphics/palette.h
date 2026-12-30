/**
 * @file    include/chicken/graphics/palette.h
 * @brief   Theme colours addressed by a one-byte index.
 * @usage   Scrollback cells store the index; renderers look up the RGB value.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_GRAPHICS_PALETTE_H
#define CHICKEN_GRAPHICS_PALETTE_H

#include <chicken/graphics/theme.h>
#include <stdint.h>

namespace chicken::graphics {

/** @brief Index of a theme colour. */
enum class Color : uint8_t { Background, Surface, Accent, Text, Info, Success, Error };

/** @brief @param color Index. @return 0x00RRGGBB; unknown values give TEXT. */
constexpr uint32_t color_rgb(Color color) {
    switch (color) {
        case Color::Background: return theme::BACKGROUND;
        case Color::Surface: return theme::SURFACE;
        case Color::Accent: return theme::ACCENT;
        case Color::Info: return theme::INFO;
        case Color::Success: return theme::SUCCESS;
        case Color::Error: return theme::ERROR;
        case Color::Text: break;
    }
    return theme::TEXT;
}

} // namespace chicken::graphics

#endif /* CHICKEN_GRAPHICS_PALETTE_H */
