/**
 * @file    src/graphics/scrollback.cpp
 * @brief   Scrollback ring, cursor movement and view arithmetic.
 * @usage   Pure logic used by the console.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/graphics/scrollback.h>

namespace chicken::graphics {

namespace {

/* --- Private Helpers --- */

int clamp(int value, int low, int high) {
    return value < low ? low : (value > high ? high : value);
}

} // namespace

void Scrollback::append_line() {
    Cell* cells = line_cells(m_end);
    for (int i = 0; i < SCROLLBACK_COLUMNS; ++i) {
        cells[i] = Cell{};
    }
    ++m_end;
    if (m_end - m_first > SCROLLBACK_LINES) {
        ++m_first; // the oldest line was just overwritten
    }
    if (m_top < m_first) {
        m_top = m_first;
    }
}

// Scrolls the live screen so the cursor is on it, keeping a scrolled view on
// the same text for as long as that text exists.
void Scrollback::follow_cursor() {
    const uint64_t shown = view_top();
    if (m_line >= m_top + static_cast<uint64_t>(m_rows)) {
        m_top = m_line - static_cast<uint64_t>(m_rows) + 1;
    }
    if (m_view_offset > 0) {
        const uint64_t offset = m_top > shown ? m_top - shown : 0;
        m_view_offset = clamp(static_cast<int>(offset), 0, max_offset());
    }
}

void Scrollback::next_line() {
    ++m_line;
    m_column = 0;
    if (m_line == m_end) {
        append_line();
    }
    follow_cursor();
}

void Scrollback::write_cell(char c, Color color) {
    line_cells(m_line)[m_column] = Cell{c, static_cast<uint8_t>(color)};
    ++m_column;
}

/* --- Public API --- */

void Scrollback::init(int columns, int rows) {
    m_columns = clamp(columns, 1, SCROLLBACK_COLUMNS);
    m_rows = clamp(rows, 1, SCROLLBACK_LINES);
    clear();
}

void Scrollback::clear() {
    m_first = m_end = m_top = m_line = 0;
    m_column = 0;
    m_view_offset = 0;
    m_damage = Damage{};
    append_line();
}

void Scrollback::new_page() {
    m_view_offset = 0;
    // Reuse the last line if it is still empty.
    bool blank = true;
    for (int i = 0; i < m_columns; ++i) {
        blank = blank && line_cells(m_end - 1)[i].ch == 0;
    }
    if (!blank) {
        append_line();
    }
    m_line = m_top = m_end - 1;
    m_column = 0;
    m_damage = Damage{};
}

void Scrollback::put_char(char c, Color color) {
    m_damage = Damage{m_line, 0, 0};
    if (m_columns == 0) {
        return; // not initialised
    }
    if (c == '\n') {
        next_line();
    } else if (c == '\r') {
        m_column = 0;
    } else if (c == '\b') {
        if (m_column > 0) {
            --m_column;
        } else if (m_line > m_top) {
            --m_line;
            m_column = m_columns - 1;
        } else {
            return; // never erase above the screen
        }
        line_cells(m_line)[m_column] = Cell{0, static_cast<uint8_t>(color)};
        m_damage = Damage{m_line, m_column, m_column + 1};
    } else {
        if (m_column >= m_columns) {
            next_line(); // deferred wrap avoids blank lines after full rows
        }
        const int begin = m_column;
        if (c == '\t') {
            do {
                write_cell(' ', color);
            } while (m_column % 4 != 0 && m_column < m_columns);
        } else {
            write_cell(c, color);
        }
        m_damage = Damage{m_line, begin, m_column};
    }
}

void Scrollback::set_cursor(uint64_t line, int column) {
    if (line < m_first) {
        line = m_first;
    }
    while (line >= m_end) {
        append_line();
    }
    m_line = line;
    m_column = clamp(column, 0, m_columns);
    follow_cursor();
    m_damage = Damage{m_line, 0, 0};
}

void Scrollback::scroll_view(int delta) {
    // 64-bit sum so that extreme deltas cannot overflow.
    int64_t offset = static_cast<int64_t>(m_view_offset) + delta;
    offset = offset < 0 ? 0 : offset;
    offset = offset > max_offset() ? max_offset() : offset;
    m_view_offset = static_cast<int>(offset);
}

Cell Scrollback::cell_at(int screen_row, int column) const {
    if (screen_row < 0 || screen_row >= m_rows || column < 0 || column >= m_columns) {
        return Cell{};
    }
    const uint64_t line = view_top() + static_cast<uint64_t>(screen_row);
    return line < m_end ? m_cells[line % SCROLLBACK_LINES][column] : Cell{};
}

} // namespace chicken::graphics
