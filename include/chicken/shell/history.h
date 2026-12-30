/**
 * @file    include/chicken/shell/history.h
 * @brief   Ring of recent commands with Up/Down navigation.
 * @usage   Filled by the line editor; listed by the history command.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_SHELL_HISTORY_H
#define CHICKEN_SHELL_HISTORY_H

#include <chicken/shell/line_buffer.h>

namespace chicken::shell {

/** @brief Commands retained. */
constexpr size_t HISTORY_CAPACITY = 32;

/** @brief Command history that remembers the unsent draft while browsing. */
class CommandHistory {
public:
    /** @brief Record a submitted line (not empty or a repeat) and stop browsing. @param line Text. */
    void push(const char* line);
    /** @brief Step back. @param draft Current line, saved on the first step. @return Entry, or nullptr at the oldest. */
    const char* older(const char* draft);
    /** @brief Step forward. @return Entry or the saved draft; nullptr if not browsing. */
    const char* newer();
    /** @brief Stop browsing and discard the draft. */
    void reset_navigation() { m_back = 0; }
    /** @brief @return Entries held. */
    size_t count() const { return m_count; }
    /** @brief @param index 0 is the oldest. @return Entry, or "" if out of range. */
    const char* entry(size_t index) const;

private:
    char m_entries[HISTORY_CAPACITY][LINE_CAPACITY]{};
    char m_draft[LINE_CAPACITY]{};
    size_t m_first = 0;
    size_t m_count = 0;
    size_t m_back = 0; // 0 = editing the draft, 1 = newest entry
};

/** @brief The shell's history. */
extern CommandHistory g_history;

} // namespace chicken::shell

#endif /* CHICKEN_SHELL_HISTORY_H */
