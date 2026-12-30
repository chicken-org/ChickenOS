/**
 * @file    include/chicken/shell/line_editor.h
 * @brief   Bounds-checked single line input.
 * @usage   The shell reads each command through it.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#ifndef CHICKEN_SHELL_LINE_EDITOR_H
#define CHICKEN_SHELL_LINE_EDITOR_H

#include <stddef.h>

namespace chicken::shell {

/**
 * @brief Echo keys until Enter; Backspace edits.
 * @param buffer   Receives the NUL-terminated line.
 * @param capacity Buffer size, at least 1.
 */
void read_line(char* buffer, size_t capacity);

} // namespace chicken::shell

#endif /* CHICKEN_SHELL_LINE_EDITOR_H */
