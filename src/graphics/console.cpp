/**
 * @file    src/graphics/console.cpp
 * @brief   Text console with wrapping, scrolling and cursor.
 * @usage   Used by the logger, shell and panic screen.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/graphics/console.h>
#include <chicken/graphics/font.h>
#include <chicken/graphics/framebuffer.h>
#include <chicken/lib/format.h>

namespace chicken::graphics {

Console g_console;

/* --- Private Helpers --- */

void Console::draw_cell(int column, int row, char c) {
    const int x = column * CELL_WIDTH;
    const int y = STATUS_BAR_HEIGHT + row * CELL_HEIGHT;
    const uint8_t* glyph = font_glyph(c);

    g_framebuffer.fill_rect(x, y, CELL_WIDTH, CELL_HEIGHT, m_background);
    for (int gy = 0; gy < FONT_HEIGHT; ++gy) {
        for (int gx = 0; gx < FONT_WIDTH; ++gx) {
            if (glyph[gy] & (1u << gx)) {
                g_framebuffer.fill_rect(x + gx, y + gy * 2, 1, 2, m_foreground);
            }
        }
    }
}

void Console::draw_cursor(bool visible) {
    if (m_column >= m_columns) {
        return;
    }
    g_framebuffer.fill_rect(m_column * CELL_WIDTH,
                            STATUS_BAR_HEIGHT + m_row * CELL_HEIGHT + CELL_HEIGHT - 2,
                            CELL_WIDTH, 2, visible ? theme::ACCENT : m_background);
}

void Console::new_line() {
    m_column = 0;
    if (++m_row >= m_rows) {
        g_framebuffer.scroll_up(STATUS_BAR_HEIGHT, CELL_HEIGHT, m_background);
        m_row = m_rows - 1;
    }
}

/* --- Public API --- */

void Console::init() {
    m_columns = static_cast<int>(g_framebuffer.info().width) / CELL_WIDTH;
    m_rows = (static_cast<int>(g_framebuffer.info().height) - STATUS_BAR_HEIGHT) /
             CELL_HEIGHT;
    clear();
}

void Console::clear() {
    if (m_rows <= 0) {
        return;
    }
    g_framebuffer.fill_rect(0, STATUS_BAR_HEIGHT,
                            static_cast<int>(g_framebuffer.info().width),
                            static_cast<int>(g_framebuffer.info().height), m_background);
    m_column = 0;
    m_row = 0;
    draw_cursor(true);
}

void Console::put_char(char c) {
    if (m_rows <= 0 || m_columns <= 0) {
        return;
    }
    draw_cursor(false);
    if (c == '\n') {
        new_line();
    } else if (c == '\r') {
        m_column = 0;
    } else if (c == '\t') {
        do {
            put_char(' ');
        } while (m_column % 4 != 0 && m_column < m_columns);
    } else if (c == '\b') {
        if (m_column > 0) {
            --m_column;
        } else if (m_row > 0) {
            --m_row;
            m_column = m_columns - 1;
        }
        draw_cell(m_column, m_row, ' ');
    } else {
        if (m_column >= m_columns) {
            new_line(); // deferred wrap avoids blank lines after full rows
        }
        draw_cell(m_column, m_row, c);
        ++m_column;
    }
    draw_cursor(true);
}

void Console::write(const char* text) {
    while (*text != '\0') {
        put_char(*text++);
    }
}

void Console::write_colored(const char* text, uint32_t color) {
    const uint32_t previous = m_foreground;
    m_foreground = color;
    write(text);
    m_foreground = previous;
}

void Console::write_uint(uint64_t value, unsigned base, unsigned width) {
    char buffer[FORMAT_BUFFER_SIZE];
    format_uint(buffer, sizeof(buffer), value, base, width);
    write(buffer);
}

void Console::set_colors(uint32_t foreground, uint32_t background) {
    m_foreground = foreground;
    m_background = background;
}

void Console::ensure_line_start() {
    if (m_column != 0) {
        put_char('\n');
    }
}

} // namespace chicken::graphics
