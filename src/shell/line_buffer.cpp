/**
 * @file    src/shell/line_buffer.cpp
 * @brief   Insertion, deletion and cursor movement.
 * @usage   Used by the line editor and host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/lib/string.h>
#include <chicken/shell/line_buffer.h>

namespace chicken::shell {

/* --- Public API --- */

void LineBuffer::set(const char* text) {
    m_length = str_copy(m_text, sizeof(m_text), text);
    m_cursor = m_length;
}

bool LineBuffer::insert(char c) {
    if (m_length + 1 >= LINE_CAPACITY) {
        return false;
    }
    for (size_t i = m_length; i > m_cursor; --i) {
        m_text[i] = m_text[i - 1];
    }
    m_text[m_cursor++] = c;
    m_text[++m_length] = '\0';
    return true;
}

bool LineBuffer::erase() {
    if (m_cursor >= m_length) {
        return false;
    }
    for (size_t i = m_cursor; i < m_length; ++i) {
        m_text[i] = m_text[i + 1]; // includes the NUL
    }
    --m_length;
    return true;
}

bool LineBuffer::backspace() { return left() && erase(); }

bool LineBuffer::left() {
    if (m_cursor == 0) {
        return false;
    }
    --m_cursor;
    return true;
}

bool LineBuffer::right() {
    if (m_cursor >= m_length) {
        return false;
    }
    ++m_cursor;
    return true;
}

bool LineBuffer::word_left() {
    const size_t before = m_cursor;
    while (m_cursor > 0 && m_text[m_cursor - 1] == ' ') {
        --m_cursor;
    }
    while (m_cursor > 0 && m_text[m_cursor - 1] != ' ') {
        --m_cursor;
    }
    return m_cursor != before;
}

bool LineBuffer::word_right() {
    const size_t before = m_cursor;
    while (m_cursor < m_length && m_text[m_cursor] != ' ') {
        ++m_cursor;
    }
    while (m_cursor < m_length && m_text[m_cursor] == ' ') {
        ++m_cursor;
    }
    return m_cursor != before;
}

bool LineBuffer::kill_to_start() {
    if (m_cursor == 0) {
        return false;
    }
    remove(0, m_cursor);
    return true;
}

bool LineBuffer::kill_to_end() {
    if (m_cursor >= m_length) {
        return false;
    }
    m_length = m_cursor;
    m_text[m_length] = '\0';
    return true;
}

bool LineBuffer::delete_word_left() {
    const size_t end = m_cursor;
    if (!word_left()) {
        return false;
    }
    remove(m_cursor, end);
    return true;
}

void LineBuffer::remove(size_t begin, size_t end) {
    memmove(m_text + begin, m_text + end, m_length - end + 1); // with the NUL
    m_length -= end - begin;
    m_cursor = begin;
}

} // namespace chicken::shell
