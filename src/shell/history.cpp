/**
 * @file    src/shell/history.cpp
 * @brief   Fixed-size command ring.
 * @usage   Pure logic; no console access.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/lib/string.h>
#include <chicken/shell/history.h>

namespace chicken::shell {

CommandHistory g_history;

namespace {

/* --- Private Helpers --- */

void copy_line(char (&out)[LINE_CAPACITY], const char* text) {
    size_t i = 0;
    for (; text[i] != '\0' && i + 1 < LINE_CAPACITY; ++i) {
        out[i] = text[i];
    }
    out[i] = '\0';
}

bool is_blank(const char* text) {
    while (*text == ' ') {
        ++text;
    }
    return *text == '\0';
}

} // namespace

/* --- Public API --- */

void CommandHistory::push(const char* line) {
    reset_navigation();
    if (is_blank(line) || (m_count > 0 && strcmp(entry(m_count - 1), line) == 0)) {
        return;
    }
    copy_line(m_entries[(m_first + m_count) % HISTORY_CAPACITY], line);
    if (m_count < HISTORY_CAPACITY) {
        ++m_count;
    } else {
        m_first = (m_first + 1) % HISTORY_CAPACITY;
    }
}

const char* CommandHistory::older(const char* draft) {
    if (m_back >= m_count) {
        return nullptr;
    }
    if (m_back == 0) {
        copy_line(m_draft, draft);
    }
    ++m_back;
    return entry(m_count - m_back);
}

const char* CommandHistory::newer() {
    if (m_back == 0) {
        return nullptr;
    }
    --m_back;
    return m_back == 0 ? m_draft : entry(m_count - m_back);
}

const char* CommandHistory::entry(size_t index) const {
    return index < m_count ? m_entries[(m_first + index) % HISTORY_CAPACITY] : "";
}

} // namespace chicken::shell
