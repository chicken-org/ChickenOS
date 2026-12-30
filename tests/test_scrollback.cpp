/**
 * @file    tests/test_scrollback.cpp
 * @brief   Tests for the scrollback model.
 * @usage   Part of `make test`.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/graphics/scrollback.h>

#include "test.h"

using namespace chicken::graphics;

namespace {

Scrollback book;

void put(const char* text, Color color = Color::Text) {
    while (*text != '\0') book.put_char(*text++, color);
}

bool row_is(int row, const char* expected) {
    int column = 0;
    for (; expected[column] != '\0'; ++column) {
        if (book.cell_at(row, column).ch != expected[column]) return false;
    }
    const char next = book.cell_at(row, column).ch;
    return next == 0 || next == ' ';
}

// One line per number: a letter pair that identifies it.
void put_numbered(int i) {
    book.put_char('\n', Color::Text);
    book.put_char(static_cast<char>('A' + i / 26 % 26), Color::Text);
    book.put_char(static_cast<char>('A' + i % 26), Color::Text);
}

} // namespace

void test_scrollback() {
    book.init(8, 3);
    put("abcdefgh");
    CHECK(book.cursor_column() == 8 && book.cursor_line() == 0); // wrap deferred
    book.put_char('\n', Color::Text);
    CHECK(book.cursor_line() == 1); // no blank line in between
    book.clear();
    put("abcdefghij");
    CHECK(row_is(0, "abcdefgh") && row_is(1, "ij"));
    book.put_char('\b', Color::Text);
    book.put_char('\b', Color::Text);
    book.put_char('\b', Color::Text); // back onto the previous row
    CHECK(row_is(0, "abcdefg") && row_is(1, "") && book.cursor_column() == 7);
    book.clear();
    book.put_char('\b', Color::Text);
    CHECK(book.cursor_column() == 0);
    put("a\tb\rZ");
    CHECK(row_is(0, "Z   b"));
    book.clear();
    put("abcdefg\t");
    CHECK(book.cursor_column() == 8); // tab stops at the edge

    book.clear();
    put("x", Color::Error);
    put("y", Color::Success);
    CHECK(book.cell_at(0, 0).color == static_cast<uint8_t>(Color::Error));
    CHECK(book.cell_at(0, 1).color == static_cast<uint8_t>(Color::Success));
    CHECK(book.cell_at(-1, 0).ch == 0 && book.cell_at(3, 0).ch == 0);
    CHECK(book.cell_at(0, -1).ch == 0 && book.cell_at(0, 8).ch == 0);

    book.clear();
    for (int i = 0; i < 700; ++i) put_numbered(i);
    CHECK(book.max_offset() == SCROLLBACK_LINES - 3);
    CHECK(row_is(2, "AX")); // line 699 is at the bottom
    book.scroll_view(1000000);
    CHECK(book.view_offset() == book.max_offset());
    book.scroll_view(-2147483647 - 1);
    CHECK(book.view_offset() == 0);
    book.scroll_view(2147483647);
    CHECK(book.view_offset() == book.max_offset());
    book.jump_bottom();
    CHECK(book.view_offset() == 0);
    book.jump_top();
    CHECK(book.view_offset() == book.max_offset());
    // 700 numbered lines plus the first: the oldest kept is number 188.
    const char oldest[] = {static_cast<char>('A' + 188 / 26), static_cast<char>('A' + 188 % 26), 0};
    CHECK(row_is(0, oldest));

    // A scrolled view stays on the same text while output arrives.
    book.clear();
    for (int i = 0; i < 20; ++i) put_numbered(i);
    book.scroll_view(5);
    const char held = book.cell_at(0, 1).ch;
    put_numbered(20);
    put_numbered(21);
    CHECK(book.view_offset() == 7 && book.cell_at(0, 1).ch == held);
    for (int i = 0; i < 2000; ++i) put_numbered(i);
    CHECK(book.view_offset() == book.max_offset()); // text evicted: clamp

    // New page keeps history; clear drops it.
    book.clear();
    put("one\ntwo");
    book.new_page();
    CHECK(row_is(0, "") && book.cursor_column() == 0 && book.max_offset() == 2);
    book.new_page();
    CHECK(book.max_offset() == 2); // already blank
    book.scroll_view(2);
    CHECK(row_is(0, "one") && row_is(1, "two"));
    book.clear();
    CHECK(book.view_offset() == 0 && book.max_offset() == 0 && row_is(0, ""));

    // Positioning creates lines and scrolls as needed.
    book.set_cursor(5, 3);
    CHECK(book.cursor_line() == 5 && book.cursor_column() == 3 && book.live_top() == 3);
    book.set_cursor(0, 99);
    CHECK(book.cursor_column() == 8);

    book.init(100000, 0); // clamped
    CHECK(book.columns() == SCROLLBACK_COLUMNS && book.rows() == 1);
    for (int i = 0; i < SCROLLBACK_COLUMNS * 3; ++i) book.put_char('w', Color::Text);
    CHECK(book.cursor_line() == 2);
}
