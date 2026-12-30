/**
 * @file    src/graphics/console.cpp
 * @brief   Draws the scrollback model, incrementally where possible.
 * @usage   Used by the logger, shell and panic screen.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/graphics/console.h>
#include <chicken/graphics/framebuffer.h>
#include <chicken/graphics/scrollback.h>
#include <chicken/graphics/scrollbar.h>
#include <chicken/lib/format.h>

namespace chicken::graphics {

Console g_console;

namespace {

Scrollback text; // about 256 KiB of .bss

} // namespace

/* --- Private Helpers --- */

void Console::draw_cell(int screen_row, int column) {
    const Cell cell = text.cell_at(screen_row, column);
    const int x = column * CELL_WIDTH;
    const int y = STATUS_BAR_HEIGHT + screen_row * CELL_HEIGHT;
    const uint32_t foreground = color_rgb(static_cast<Color>(cell.color));
    const uint32_t background = color_rgb(m_background);

    if (cell.ch == CELL_BLOCK) {
        g_framebuffer.fill_rect(x, y, CELL_WIDTH, CELL_HEIGHT, background);
        g_framebuffer.fill_rect(x, y + 1, CELL_WIDTH, CELL_HEIGHT - 2, foreground);
        // Edges keep dark swatches visible on the dark background.
        g_framebuffer.fill_rect(x, y + 1, CELL_WIDTH, 1, theme::TEXT);
        g_framebuffer.fill_rect(x, y + CELL_HEIGHT - 2, CELL_WIDTH, 1, theme::TEXT);
    } else {
        g_framebuffer.draw_glyph(x, y, cell.ch != 0 ? cell.ch : ' ', foreground, background);
    }
}

// The cursor exists only on the live view. Hiding it redraws the cell below.
void Console::draw_cursor(bool visible) {
    if (text.view_offset() != 0 || text.cursor_column() >= text.columns()) {
        return;
    }
    const int row = static_cast<int>(text.cursor_line() - text.live_top());
    if (row < 0 || row >= text.rows()) {
        return;
    }
    if (visible) {
        g_framebuffer.fill_rect(text.cursor_column() * CELL_WIDTH,
                                STATUS_BAR_HEIGHT + (row + 1) * CELL_HEIGHT - 2,
                                CELL_WIDTH, 2, theme::ACCENT);
    } else {
        draw_cell(row, text.cursor_column());
    }
}

void Console::repaint() {
    g_framebuffer.fill_rect(0, STATUS_BAR_HEIGHT,
                            static_cast<int>(g_framebuffer.info().width),
                            static_cast<int>(g_framebuffer.info().height) - STATUS_BAR_HEIGHT,
                            color_rgb(m_background));
    for (int row = 0; row < text.rows(); ++row) {
        for (int column = 0; column < text.columns(); ++column) {
            if (text.cell_at(row, column).ch != 0) {
                draw_cell(row, column);
            }
        }
    }
    draw_scrollbar();
}

// Only shown while scrolled back; a full repaint erases it on return.
void Console::draw_scrollbar() {
    if (text.view_offset() == 0) {
        return;
    }
    const int x = static_cast<int>(g_framebuffer.info().width) - SCROLLBAR_WIDTH;
    const int track = static_cast<int>(g_framebuffer.info().height) - STATUS_BAR_HEIGHT;
    const ScrollThumb thumb = scroll_thumb(text.rows(), text.rows() + text.max_offset(),
                                           text.view_offset(), track);
    g_framebuffer.fill_rect(x, STATUS_BAR_HEIGHT, SCROLLBAR_WIDTH, track, theme::SURFACE);
    g_framebuffer.fill_rect(x, STATUS_BAR_HEIGHT + thumb.y, SCROLLBAR_WIDTH, thumb.height,
                            theme::ACCENT);
}

// Brings the pixels up to date after one model operation.
void Console::sync(uint64_t view_top_before) {
    const uint64_t top = text.view_top();
    if (top != view_top_before) {
        const uint64_t moved = top - view_top_before;
        // Fast path: live output advancing by less than a screen.
        if (text.view_offset() == 0 && top > view_top_before &&
            moved < static_cast<uint64_t>(text.rows())) {
            g_framebuffer.scroll_up(STATUS_BAR_HEIGHT,
                                    static_cast<int>(moved) * CELL_HEIGHT,
                                    color_rgb(m_background));
        } else {
            repaint();
            return;
        }
    }
    const Damage& damage = text.damage();
    if (damage.line >= top && damage.line - top < static_cast<uint64_t>(text.rows())) {
        for (int column = damage.begin; column < damage.end; ++column) {
            draw_cell(static_cast<int>(damage.line - top), column);
        }
    }
    draw_scrollbar(); // new output changes the proportions of a scrolled view
}

// One character with the cursor already hidden.
void Console::emit(char c, Color color) {
    const uint64_t before = text.view_top();
    text.put_char(c, color);
    sync(before);
}

// Hides and restores the cursor once around the whole run.
void Console::emit_string(const char* string, Color color) {
    if (!m_ready) {
        return;
    }
    draw_cursor(false);
    while (*string != '\0') {
        emit(*string++, color);
    }
    draw_cursor(true);
}

/* --- Public API --- */

void Console::init() {
    // The right margin belongs to the scrollbar, so text never paints over it.
    text.init((static_cast<int>(g_framebuffer.info().width) - SCROLLBAR_WIDTH -
               SCROLLBAR_GAP) /
                  CELL_WIDTH,
              (static_cast<int>(g_framebuffer.info().height) - STATUS_BAR_HEIGHT) /
                  CELL_HEIGHT);
    m_ready = g_framebuffer.ready();
    clear();
}

void Console::clear() {
    if (!m_ready) {
        return;
    }
    text.clear();
    repaint();
    draw_cursor(true);
}

void Console::new_page() {
    if (!m_ready) {
        return;
    }
    text.new_page();
    repaint();
    draw_cursor(true);
}

void Console::put_char(char c) {
    const char string[2] = {c, '\0'};
    emit_string(string, m_foreground);
}

void Console::write(const char* string) { emit_string(string, m_foreground); }

void Console::write_colored(const char* string, Color color) { emit_string(string, color); }

void Console::write_blocks(Color color, int count) {
    if (!m_ready) {
        return;
    }
    draw_cursor(false);
    for (int i = 0; i < count; ++i) {
        emit(CELL_BLOCK, color);
    }
    draw_cursor(true);
}

void Console::write_uint(uint64_t value, unsigned base, unsigned width) {
    char buffer[FORMAT_BUFFER_SIZE];
    format_uint(buffer, sizeof(buffer), value, base, width);
    write(buffer);
}

void Console::set_colors(Color foreground, Color background) {
    m_foreground = foreground;
    m_background = background;
}

void Console::ensure_line_start() {
    if (text.cursor_column() != 0) {
        put_char('\n');
    }
}

TextPosition Console::position() const {
    return {text.cursor_line(), text.cursor_column()};
}

void Console::move_to(TextPosition start, size_t offset) {
    if (!m_ready) {
        return;
    }
    const uint64_t cell = static_cast<uint64_t>(start.column) + offset;
    const uint64_t columns = static_cast<uint64_t>(text.columns());
    draw_cursor(false);
    const uint64_t before = text.view_top();
    text.set_cursor(start.line + cell / columns, static_cast<int>(cell % columns));
    sync(before);
    draw_cursor(true);
}

void Console::scroll_view(int delta) {
    const int before = text.view_offset();
    text.scroll_view(delta);
    if (m_ready && text.view_offset() != before) {
        repaint();
        draw_cursor(true);
    }
}

void Console::scroll_to_top() { scroll_view(text.max_offset() - text.view_offset()); }

void Console::scroll_to_bottom() { scroll_view(-text.view_offset()); }

int Console::view_offset() const { return text.view_offset(); }

int Console::rows() const { return text.rows(); }

} // namespace chicken::graphics
