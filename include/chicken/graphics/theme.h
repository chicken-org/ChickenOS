/**
 * @file    include/chicken/graphics/theme.h
 * @brief   ChickenOS colour palette (0x00RRGGBB).
 * @usage   Shared by console, status bar, panic screen and shell.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_GRAPHICS_THEME_H
#define CHICKEN_GRAPHICS_THEME_H

#include <stdint.h>

namespace chicken::graphics::theme {

constexpr uint32_t BACKGROUND = 0x141820; /**< Dark Charcoal Slate. */
constexpr uint32_t SURFACE = 0x1E2530;    /**< Deep Slate. */
constexpr uint32_t ACCENT = 0xF5B041;     /**< Golden Amber. */
constexpr uint32_t TEXT = 0xF0F3F5;       /**< Warm White. */
constexpr uint32_t INFO = 0x48C9B0;       /**< Soft Teal. */
constexpr uint32_t SUCCESS = 0x58D68D;    /**< Mint Green. */
constexpr uint32_t ERROR = 0xE74C3C;      /**< Crimson. */

} // namespace chicken::graphics::theme

#endif /* CHICKEN_GRAPHICS_THEME_H */
