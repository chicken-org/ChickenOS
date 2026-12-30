/**
 * @file    include/chicken/graphics/console.h
 * @brief   Pixel text console and status bar.
 * @usage   All on-screen text goes through g_console.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#ifndef CHICKEN_GRAPHICS_CONSOLE_H
#define CHICKEN_GRAPHICS_CONSOLE_H

#include <chicken/graphics/theme.h>
#include <stdint.h>

namespace chicken::graphics {

constexpr int CELL_WIDTH = 8;        /**< Character cell width. */
constexpr int CELL_HEIGHT = 16;      /**< Glyphs are doubled vertically. */
constexpr int STATUS_BAR_HEIGHT = 24; /**< Pixels reserved at the top. */

/** @brief Scrolling text viewport below the status bar. */
class Console {
public:
    /** @brief Size the grid from the framebuffer and clear it. */
    void init();
    /** @brief Erase the viewport and home the cursor. */
    void clear();
    /** @brief Print one character; handles newline, return, tab and backspace. @param c Character. */
    void put_char(char c);
    /** @brief Print a string. @param text NUL-terminated string. */
    void write(const char* text);
    /** @brief Print a string in a colour, then restore. @param text String. @param color RGB. */
    void write_colored(const char* text, uint32_t color);
    /** @brief Print a number. @param value Number. @param base Radix. @param width Zero-padded minimum digits. */
    void write_uint(uint64_t value, unsigned base = 10, unsigned width = 1);
    /** @brief Set text colours. @param foreground RGB. @param background RGB. */
    void set_colors(uint32_t foreground, uint32_t background);
    /** @brief Start a new line if the cursor is mid-line. */
    void ensure_line_start();
    /** @brief Locate the current text row for direct drawing. @return Pixel y of its top edge. */
    int cursor_y() const { return STATUS_BAR_HEIGHT + m_row * CELL_HEIGHT; }

private:
    void draw_cell(int column, int row, char c);
    void draw_cursor(bool visible);
    void new_line();

    int m_columns = 0;
    int m_rows = 0;
    int m_column = 0;
    int m_row = 0;
    uint32_t m_foreground = theme::TEXT;
    uint32_t m_background = theme::BACKGROUND;
};

/** @brief The system console. */
extern Console g_console;

/** @brief Draw "ChickenOS vX | x86_64 | WxHxBPP" across the top. */
void draw_status_bar();

} // namespace chicken::graphics

#endif /* CHICKEN_GRAPHICS_CONSOLE_H */
