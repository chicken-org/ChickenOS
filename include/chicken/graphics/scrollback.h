/**
 * @file    include/chicken/graphics/scrollback.h
 * @brief   Colour text history with a movable view; no hardware dependency.
 * @usage   The console's model of the screen; also built by host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_GRAPHICS_SCROLLBACK_H
#define CHICKEN_GRAPHICS_SCROLLBACK_H

#include <chicken/graphics/palette.h>
#include <stdint.h>

namespace chicken::graphics {

constexpr int SCROLLBACK_LINES = 512;   /**< Lines retained. */
constexpr int SCROLLBACK_COLUMNS = 256; /**< Widest supported row. */
/** @brief Cell character drawn as a solid block of its colour. */
constexpr char CELL_BLOCK = 1;

/** @brief One character cell. A zero character is blank. */
struct Cell {
    char ch;       /**< Character. */
    uint8_t color; /**< A Color index. */
};

/** @brief Columns of one line changed by the last operation. */
struct Damage {
    uint64_t line;  /**< Line identifier. */
    int begin, end; /**< Columns [begin, end); empty if equal. */
};

/**
 * @brief Ring of lines. Lines have identifiers that only increase, so a
 * position stays meaningful while older text is discarded.
 * Members are zero-initialised so the object lives in .bss; call init().
 */
class Scrollback {
public:
    /** @brief Set the screen size (clamped to the limits) and clear. @param columns Width. @param rows Height. */
    void init(int columns, int rows);
    /** @brief Drop all history and home the cursor. */
    void clear();
    /** @brief Start a blank screen, keeping history above it. */
    void new_page();
    /** @brief Write at the cursor; handles \n \r \t \b and wraps lazily. @param c Character. @param color Colour. */
    void put_char(char c, Color color);
    /** @brief Move the cursor, creating blank lines if needed. @param line Identifier. @param column 0..columns(). */
    void set_cursor(uint64_t line, int column);
    /** @brief Move the view. @param delta Positive scrolls toward history. */
    void scroll_view(int delta);
    /** @brief Show the oldest text. */
    void jump_top() { m_view_offset = max_offset(); }
    /** @brief Follow live output. */
    void jump_bottom() { m_view_offset = 0; }

    /** @brief @return Lines the view is above the live screen. */
    int view_offset() const { return m_view_offset; }
    /** @brief @return Largest valid view_offset(). */
    int max_offset() const { return static_cast<int>(m_top - m_first); }
    /** @brief Cell visible at a screen position. @param screen_row Row. @param column Column. @return Cell; blank outside. */
    Cell cell_at(int screen_row, int column) const;

    /** @brief @return Screen width in cells. */
    int columns() const { return m_columns; }
    /** @brief @return Screen height in rows. */
    int rows() const { return m_rows; }
    /** @brief @return Cursor column; equals columns() while a wrap is pending. */
    int cursor_column() const { return m_column; }
    /** @brief @return Identifier of the cursor's line. */
    uint64_t cursor_line() const { return m_line; }
    /** @brief @return Identifier of the first row of the live screen. */
    uint64_t live_top() const { return m_top; }
    /** @brief @return Identifier of the first visible row. */
    uint64_t view_top() const { return m_top - static_cast<uint64_t>(m_view_offset); }
    /** @brief @return Cells changed by the last put_char(). */
    const Damage& damage() const { return m_damage; }

private:
    Cell* line_cells(uint64_t line) { return m_cells[line % SCROLLBACK_LINES]; }
    void append_line();
    void follow_cursor();
    void next_line();
    void write_cell(char c, Color color);

    Cell m_cells[SCROLLBACK_LINES][SCROLLBACK_COLUMNS]{};
    uint64_t m_first = 0; // oldest retained line
    uint64_t m_end = 0;   // one past the newest line
    uint64_t m_top = 0;   // first row of the live screen
    uint64_t m_line = 0;  // cursor line
    int m_column = 0;
    int m_columns = 0;
    int m_rows = 0;
    int m_view_offset = 0;
    Damage m_damage{};
};

} // namespace chicken::graphics

#endif /* CHICKEN_GRAPHICS_SCROLLBACK_H */
