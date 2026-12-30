/**
 * @file    include/chicken/shell/completion.h
 * @brief   Prefix matching for Tab completion.
 * @usage   The line editor passes the command names.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_SHELL_COMPLETION_H
#define CHICKEN_SHELL_COMPLETION_H

#include <stddef.h>

namespace chicken::shell {

/**
 * @brief Test whether a name begins with the typed prefix.
 * @param name   Candidate.
 * @param prefix Typed text, not NUL-terminated.
 * @param length Prefix length.
 * @return true if it matches.
 */
bool matches_prefix(const char* name, const char* prefix, size_t length);

/**
 * @brief Find the word being completed: the first word, cursor at its end.
 * @param line   Command line.
 * @param cursor Cursor index.
 * @param start  Receives the word's first index.
 * @return false if Tab should do nothing here.
 */
bool completion_word(const char* line, size_t cursor, size_t& start);

} // namespace chicken::shell

#endif /* CHICKEN_SHELL_COMPLETION_H */
