/**
 * @file    src/shell/completion.cpp
 * @brief   Completion word selection and matching.
 * @usage   Pure logic used by the line editor.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/shell/completion.h>

namespace chicken::shell {

/* --- Public API --- */

bool matches_prefix(const char* name, const char* prefix, size_t length) {
    for (size_t i = 0; i < length; ++i) {
        if (name[i] == '\0' || name[i] != prefix[i]) {
            return false;
        }
    }
    return true;
}

bool completion_word(const char* line, size_t cursor, size_t& start) {
    start = 0;
    while (start < cursor && line[start] == ' ') {
        ++start;
    }
    for (size_t i = start; i < cursor; ++i) {
        if (line[i] == ' ') {
            return false; // already in the arguments
        }
    }
    return line[cursor] == '\0' || line[cursor] == ' ';
}

} // namespace chicken::shell
