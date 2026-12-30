/**
 * @file    tests/test_shell.cpp
 * @brief   Tests for line editing, history and completion.
 * @usage   Part of `make test`.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/lib/string.h>
#include <chicken/shell/completion.h>
#include <chicken/shell/history.h>

#include "test.h"

using namespace chicken::shell;

namespace {

bool same(const char* a, const char* b) { return a != nullptr && strcmp(a, b) == 0; }

void test_line_buffer() {
    LineBuffer line;
    CHECK(!line.backspace() && !line.erase() && !line.left() && !line.right());
    line.set("ac");
    CHECK(line.left() && line.insert('b') && same(line.text(), "abc") && line.cursor() == 2);
    CHECK(line.erase() && same(line.text(), "ab"));
    line.home();
    CHECK(line.erase() && same(line.text(), "b") && !line.backspace());
    line.end();
    CHECK(line.backspace() && same(line.text(), ""));
    for (size_t i = 0; i + 1 < LINE_CAPACITY; ++i) CHECK(line.insert('x'));
    line.home();
    CHECK(!line.insert('y') && line.length() == LINE_CAPACITY - 1);
}

void test_history() {
    static CommandHistory history;
    CHECK(history.older("d") == nullptr && history.newer() == nullptr);
    history.push("");
    history.push("   ");
    history.push("one");
    history.push("one");
    history.push("two");
    CHECK(history.count() == 2 && same(history.entry(0), "one") && same(history.entry(2), ""));
    CHECK(same(history.older("draft"), "two"));
    CHECK(same(history.older("ignored"), "one"));
    CHECK(history.older("ignored") == nullptr); // clamped at the oldest
    CHECK(same(history.newer(), "two"));
    CHECK(same(history.newer(), "draft"));
    CHECK(history.newer() == nullptr);
    history.older("unsent");
    history.push("three"); // submitting resets navigation
    CHECK(history.newer() == nullptr && same(history.older(""), "three"));
    history.reset_navigation();
    char name[] = "cmd A";
    for (int i = 0; i < 40; ++i) {
        name[4] = static_cast<char>('A' + i);
        history.push(name);
    }
    CHECK(history.count() == HISTORY_CAPACITY);
    CHECK(history.entry(0)[4] == 'A' + 8 && history.entry(31)[4] == 'A' + 39);
}

void test_completion() {
    CHECK(matches_prefix("help", "he", 2) && matches_prefix("help", "", 0));
    CHECK(!matches_prefix("he", "help", 4) && !matches_prefix("halt", "he", 2));
    size_t start = 9;
    CHECK(completion_word("he", 2, start) && start == 0);
    CHECK(completion_word("  he", 4, start) && start == 2);
    CHECK(completion_word("", 0, start) && start == 0);
    CHECK(!completion_word("echo he", 7, start)); // arguments
    CHECK(!completion_word("help", 2, start));    // inside a word
}

} // namespace

void test_shell_logic() {
    test_line_buffer();
    test_history();
    test_completion();
}
