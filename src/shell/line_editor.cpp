/**
 * @file    src/shell/line_editor.cpp
 * @brief   Key handling and redraw for the command line.
 * @usage   Called by the shell loop.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/cpu.h>
#include <chicken/drivers/keyboard.h>
#include <chicken/drivers/pit.h>
#include <chicken/graphics/console.h>
#include <chicken/lib/string.h>
#include <chicken/shell/command.h>
#include <chicken/shell/completion.h>
#include <chicken/shell/history.h>
#include <chicken/shell/line_editor.h>

namespace chicken::shell {

using graphics::g_console;

namespace {

/* --- Internal Constants --- */

constexpr const char* PROMPT = "coop> ";

/* --- Private Helpers --- */

void update_status() {
    graphics::status_bar_update(pit_uptime_seconds(), g_console.view_offset());
}

/** The line as it appears on screen. */
struct Screen {
    graphics::TextPosition start{}; // first character after the prompt
    size_t drawn = 0;               // characters currently on screen

    void prompt() {
        g_console.ensure_line_start();
        g_console.write_colored(PROMPT, graphics::Color::Accent);
        start = g_console.position();
        drawn = 0;
    }
    void place(size_t index) { g_console.move_to(start, index); }
    // Rewrites only the cells from `from` onward, then restores the cursor.
    void draw(const LineBuffer& line, size_t from) {
        place(from);
        for (size_t i = from; i < line.length(); ++i) {
            g_console.put_char(line.text()[i]);
        }
        for (size_t i = line.length(); i < drawn; ++i) {
            g_console.put_char(' '); // erase a tail that got shorter
        }
        drawn = line.length();
        place(line.cursor());
    }
};

// Returns true if the key was a scroll binding.
bool handle_scroll(const KeyEvent& key) {
    const bool shift = (key.modifiers & KEY_MOD_SHIFT) != 0 &&
                       (key.modifiers & (KEY_MOD_CTRL | KEY_MOD_ALT)) == 0;
    const int page = g_console.rows() > 2 ? g_console.rows() - 2 : 1;
    if (key.type == KEY_PAGE_UP) {
        g_console.scroll_view(page);
    } else if (key.type == KEY_PAGE_DOWN) {
        g_console.scroll_view(-page);
    } else if (shift && key.type == KEY_UP) {
        g_console.scroll_view(1);
    } else if (shift && key.type == KEY_DOWN) {
        g_console.scroll_view(-1);
    } else if (shift && key.type == KEY_HOME) {
        g_console.scroll_to_top();
    } else if (shift && key.type == KEY_END) {
        g_console.scroll_to_bottom();
    } else {
        return false;
    }
    return true;
}

// Called only by keys that act, so ignored keys leave a scrolled view alone.
void snap() { g_console.scroll_to_bottom(); }

void complete(LineBuffer& line, Screen& screen) {
    size_t start = 0;
    if (!completion_word(line.text(), line.cursor(), start)) {
        return;
    }
    const char* prefix = line.text() + start;
    const size_t length = line.cursor() - start;
    size_t matches = 0;
    const char* match = nullptr;
    for (size_t i = 0; i < command_count(); ++i) {
        if (matches_prefix(command_at(i).name, prefix, length)) {
            match = command_at(i).name;
            ++matches;
        }
    }
    if (matches == 0) {
        return;
    }
    snap();
    if (matches == 1) {
        const size_t from = line.cursor();
        for (const char* rest = match + length; *rest != '\0'; ++rest) {
            line.insert(*rest);
        }
        if (line.text()[line.cursor()] == ' ') {
            line.right();
        } else {
            line.insert(' ');
        }
        screen.draw(line, from);
    } else {
        screen.place(line.length());
        g_console.put_char('\n');
        for (size_t i = 0; i < command_count(); ++i) {
            if (matches_prefix(command_at(i).name, prefix, length)) {
                g_console.write_colored(command_at(i).name, graphics::Color::Info);
                g_console.write("  ");
            }
        }
        screen.prompt();
        screen.draw(line, 0);
    }
}

void recall(LineBuffer& line, Screen& screen, const char* entry) {
    if (entry != nullptr) {
        snap();
        line.set(entry);
        screen.draw(line, 0);
    }
}

// The cursor moved: show it.
void follow(const LineBuffer& line, Screen& screen, bool moved) {
    if (moved) {
        snap();
        screen.place(line.cursor());
    }
}

// Ctrl+A/E/U/K/W; anything else changes nothing and leaves the view alone.
void control_edit(char letter, LineBuffer& line, Screen& screen) {
    const size_t before = line.cursor();
    switch (letter) {
        case 'a':
            line.home();
            follow(line, screen, line.cursor() != before);
            break;
        case 'e':
            line.end();
            follow(line, screen, line.cursor() != before);
            break;
        case 'u':
            if (line.kill_to_start()) {
                snap();
                screen.draw(line, 0);
            }
            break;
        case 'k':
            if (line.kill_to_end()) {
                snap();
                screen.draw(line, before);
            }
            break;
        case 'w':
            if (line.delete_word_left()) {
                snap();
                screen.draw(line, line.cursor());
            }
            break;
        default: break;
    }
}

} // namespace

/* --- Public API --- */

// Sleeps between events; every timer wakeup refreshes the clock.
KeyEvent wait_for_key() {
    KeyEvent event;
    for (;;) {
        update_status(); // main-loop context, never inside an IRQ
        cpu_cli();       // close the gap between "queue empty" and HLT
        if (keyboard_try_read_event(&event)) {
            cpu_sti();
            return event;
        }
        cpu_sti_hlt();
    }
}

bool read_line(LineBuffer& line) {
    Screen screen;
    line.set("");
    g_history.reset_navigation();
    screen.prompt();

    for (;;) {
        const KeyEvent key = wait_for_key();
        if (handle_scroll(key)) {
            continue; // the draft stays untouched
        }
        // AltGr arrives as Ctrl+Alt, so shortcuts require Ctrl without Alt.
        const bool ctrl = (key.modifiers & KEY_MOD_CTRL) != 0 &&
                          (key.modifiers & KEY_MOD_ALT) == 0;
        if (ctrl && key.type == KEY_CHAR) {
            const char letter = static_cast<char>(key.ascii | 0x20);
            if (letter == 'c') {
                snap();
                screen.place(line.length());
                g_console.write("^C\n");
                g_history.reset_navigation();
                return false;
            }
            if (letter == 'l') {
                snap();
                g_console.new_page();
                screen.prompt();
                screen.draw(line, 0);
            }
            control_edit(letter, line, screen);
            continue; // other Ctrl combinations type nothing
        }

        // Modified vertical and line-end keys, and Alt+Left/Right, are unbound:
        // they must not fall through to history or cursor movement.
        if ((key.modifiers & (KEY_MOD_CTRL | KEY_MOD_ALT)) != 0 &&
            (key.type == KEY_UP || key.type == KEY_DOWN || key.type == KEY_HOME ||
             key.type == KEY_END)) {
            continue;
        }
        if ((key.modifiers & KEY_MOD_ALT) != 0 &&
            (key.type == KEY_LEFT || key.type == KEY_RIGHT)) {
            continue;
        }

        const size_t before = line.cursor();
        switch (key.type) {
            case KEY_ENTER:
                snap();
                screen.place(line.length());
                // A line that exactly fills its row is already on a fresh one.
                g_console.ensure_line_start();
                g_history.push(line.text());
                return true;
            case KEY_CHAR:
                if (!(key.modifiers & KEY_MOD_ALT) && line.insert(key.ascii)) {
                    snap();
                    screen.draw(line, before);
                }
                break;
            case KEY_BACKSPACE:
                if (line.backspace()) {
                    snap();
                    screen.draw(line, line.cursor());
                }
                break;
            case KEY_DELETE:
                if (line.erase()) {
                    snap();
                    screen.draw(line, before);
                }
                break;
            case KEY_LEFT:
                follow(line, screen, ctrl ? line.word_left() : line.left());
                break;
            case KEY_RIGHT:
                follow(line, screen, ctrl ? line.word_right() : line.right());
                break;
            case KEY_HOME: line.home(); follow(line, screen, line.cursor() != before); break;
            case KEY_END: line.end(); follow(line, screen, line.cursor() != before); break;
            case KEY_UP: recall(line, screen, g_history.older(line.text())); break;
            case KEY_DOWN: recall(line, screen, g_history.newer()); break;
            case KEY_TAB: complete(line, screen); break;
            default: break;
        }
    }
}

} // namespace chicken::shell
