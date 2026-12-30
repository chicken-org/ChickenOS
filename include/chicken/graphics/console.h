/**
 * @file    include/chicken/graphics/console.h
 * @brief   Text console with scrollback, and the status bar.
 * @usage   All on-screen text goes through g_console.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_GRAPHICS_CONSOLE_H
#define CHICKEN_GRAPHICS_CONSOLE_H

#include <chicken/graphics/palette.h>
#include <stddef.h>
#include <stdint.h>

namespace chicken::graphics {

constexpr int CELL_WIDTH = 8;         /**< Character cell width. */
constexpr int CELL_HEIGHT = 16;       /**< Character cell height. */
constexpr int STATUS_BAR_HEIGHT = 24; /**< Pixels reserved at the top. */

/** @brief A place in the text that survives scrolling. */
struct TextPosition {
    uint64_t line; /**< Line identifier. */
    int column;    /**< Column. */
};

/** @brief Renders the scrollback model below the status bar. */
class Console {
public:
    /** @brief Size the grid from the framebuffer and clear it. */
    void init();
    /** @brief Erase screen and history; the view returns to the bottom. */
    void clear();
    /** @brief Blank the screen but keep history (Ctrl+L). */
    void new_page();
    /** @brief Print one character. @param c Character. */
    void put_char(char c);
    /** @brief Print a string. @param text NUL-terminated string. */
    void write(const char* text);
    /** @brief Print a string in a colour, then restore. @param text String. @param color Colour. */
    void write_colored(const char* text, Color color);
    /** @brief Print solid colour cells. @param color Colour. @param count Cells. */
    void write_blocks(Color color, int count);
    /** @brief Print a number. @param value Number. @param base Radix. @param width Zero-padded minimum digits. */
    void write_uint(uint64_t value, unsigned base = 10, unsigned width = 1);
    /** @brief Set colours. @param foreground Text. @param background Fill. */
    void set_colors(Color foreground, Color background);
    /** @brief Start a new line if the cursor is mid-line. */
    void ensure_line_start();
    /** @brief @return Where the next character goes. */
    TextPosition position() const;
    /** @brief Move to a position, counting columns past the right edge onto later lines. @param start Origin. @param offset Cells after it. */
    void move_to(TextPosition start, size_t offset);
    /** @brief Scroll the view. @param delta Positive toward history. */
    void scroll_view(int delta);
    /** @brief Show the oldest text. */
    void scroll_to_top();
    /** @brief Return to live output. */
    void scroll_to_bottom();
    /** @brief @return Lines the view is scrolled up. */
    int view_offset() const;
    /** @brief @return Screen height in rows. */
    int rows() const;

private:
    void draw_cell(int screen_row, int column);
    void draw_cursor(bool visible);
    void repaint();
    void draw_scrollbar();
    void sync(uint64_t view_top_before);
    void emit(char c, Color color);
    void emit_string(const char* string, Color color);

    bool m_ready = false;
    Color m_foreground = Color::Text;
    Color m_background = Color::Background;
};

/** @brief The system console. */
extern Console g_console;

/** @brief Draw the whole status bar. */
void draw_status_bar();
/**
 * @brief Repaint the clock and scroll badge only if they changed.
 * Call from the main loop, never from an interrupt handler.
 * @param uptime_seconds Seconds since boot.
 * @param view_offset    Console view offset.
 */
void status_bar_update(uint64_t uptime_seconds, int view_offset);

} // namespace chicken::graphics

#endif /* CHICKEN_GRAPHICS_CONSOLE_H */
