/**
 * @file    src/shell/line_buffer.cpp
 * @brief   Insertion, deletion and cursor movement.
 * @usage   Used by the line editor and host tests.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/shell/line_buffer.h>

namespace chicken::shell {

/* --- Public API --- */

void LineBuffer::set(const char* text) {
    m_length = 0;
    while (text[m_length] != '\0' && m_length + 1 < LINE_CAPACITY) {
        m_text[m_length] = text[m_length];
        ++m_length;
    }
    m_text[m_length] = '\0';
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

} // namespace chicken::shell
