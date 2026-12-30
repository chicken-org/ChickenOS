/**
 * @file    include/chicken/shell/line_buffer.h
 * @brief   Editable fixed-capacity command line.
 * @usage   Pure logic behind the line editor.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_SHELL_LINE_BUFFER_H
#define CHICKEN_SHELL_LINE_BUFFER_H

#include <stddef.h>

namespace chicken::shell {

/** @brief Buffer size of a command line, including the NUL. */
constexpr size_t LINE_CAPACITY = 256;

/** @brief Text plus an editing cursor. Every mutator returns false if nothing changed. */
class LineBuffer {
public:
    /** @brief Replace the text; the cursor goes to the end. @param text Source, truncated to fit. */
    void set(const char* text);
    /** @brief Insert at the cursor. @param c Printable character. @return false if full. */
    bool insert(char c);
    /** @brief Delete before the cursor. */
    bool backspace();
    /** @brief Delete under the cursor. */
    bool erase();
    /** @brief Move left one. */
    bool left();
    /** @brief Move right one. */
    bool right();
    /** @brief Move to the start of the current or previous word. */
    bool word_left();
    /** @brief Move to the start of the next word, or the end of the line. */
    bool word_right();
    /** @brief Delete from the start of the line to the cursor. */
    bool kill_to_start();
    /** @brief Delete from the cursor to the end of the line. */
    bool kill_to_end();
    /** @brief Delete the spaces and word before the cursor. */
    bool delete_word_left();
    /** @brief Move to the start. */
    void home() { m_cursor = 0; }
    /** @brief Move to the end. */
    void end() { m_cursor = m_length; }
    /** @brief @return NUL-terminated text. */
    const char* text() const { return m_text; }
    /** @brief @return Characters stored. */
    size_t length() const { return m_length; }
    /** @brief @return Cursor index, 0..length(). */
    size_t cursor() const { return m_cursor; }

private:
    void remove(size_t begin, size_t end); // [begin, end); cursor to begin

    char m_text[LINE_CAPACITY]{};
    size_t m_length = 0;
    size_t m_cursor = 0;
};

} // namespace chicken::shell

#endif /* CHICKEN_SHELL_LINE_BUFFER_H */
