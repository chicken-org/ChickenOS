/**
 * @file    src/shell/line_editor.cpp
 * @brief   Keyboard line input with sleeping wait.
 * @usage   Called by the shell loop.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/arch/x86_64/cpu.h>
#include <chicken/drivers/keyboard.h>
#include <chicken/graphics/console.h>
#include <chicken/shell/line_editor.h>

namespace chicken::shell {

namespace {

/* --- Private Helpers --- */

char wait_for_key() {
    char c = 0;
    for (;;) {
        cpu_cli(); // close the gap between "buffer empty" and HLT
        if (keyboard_try_read(&c)) {
            cpu_sti();
            return c;
        }
        cpu_sti_hlt();
    }
}

} // namespace

/* --- Public API --- */

void read_line(char* buffer, size_t capacity) {
    size_t length = 0;
    for (;;) {
        const char c = wait_for_key();
        if (c == '\n') {
            break;
        }
        if (c == '\b') {
            if (length > 0) { // never erase the prompt
                --length;
                graphics::g_console.put_char('\b');
            }
        } else if (c >= ' ' && c <= '~' && length + 1 < capacity) {
            buffer[length++] = c;
            graphics::g_console.put_char(c);
        }
    }
    buffer[length] = '\0';
    graphics::g_console.put_char('\n');
}

} // namespace chicken::shell
