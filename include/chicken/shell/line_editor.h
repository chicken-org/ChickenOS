/**
 * @file    include/chicken/shell/line_editor.h
 * @brief   Interactive editing of one command line.
 * @usage   The shell reads each command through it.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_SHELL_LINE_EDITOR_H
#define CHICKEN_SHELL_LINE_EDITOR_H

#include <chicken/drivers/scancode.h>
#include <chicken/shell/line_buffer.h>

namespace chicken::shell {

/**
 * @brief Print the prompt and edit until Enter or Ctrl+C.
 * Also handles scrolling, history, completion and the status bar.
 * @param line Receives the text.
 * @return false if the line was cancelled with Ctrl+C.
 */
bool read_line(LineBuffer& line);

/** @brief Sleep until a key arrives, keeping the status bar current. @return The event. */
KeyEvent wait_for_key();

} // namespace chicken::shell

#endif /* CHICKEN_SHELL_LINE_EDITOR_H */
