/**
 * @file    src/drivers/keymap.c
 * @brief   Scancode-to-ASCII tables.
 * @usage   Keeps layout data apart from keyboard hardware handling.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/drivers/keymap.h>

/* --- Internal Constants --- */

/* Indexed by make code 0x00-0x39. 0 marks Esc, Ctrl, Shift, Alt and unused. */
static const char PLAIN[] = {
    0,    0,   '1', '2', '3', '4', '5', '6', '7',  '8',  '9', '0',  '-', '=',
    '\b', '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i',  'o', 'p',  '[', ']',
    '\n', 0,   'a', 's', 'd', 'f', 'g', 'h', 'j',  'k',  'l', ';',  '\'', '`',
    0,    '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',',  '.', '/',  0,   '*',
    0,    ' '};

static const char SHIFTED[] = {
    0,    0,   '!', '@', '#', '$', '%', '^', '&',  '*',  '(', ')', '_', '+',
    '\b', '\t', 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I',  'O', 'P', '{', '}',
    '\n', 0,   'A', 'S', 'D', 'F', 'G', 'H', 'J',  'K',  'L', ':', '"', '~',
    0,    '|', 'Z', 'X', 'C', 'V', 'B', 'N', 'M',  '<',  '>', '?', 0,   '*',
    0,    ' '};

/* --- Public API --- */

char keymap_translate(uint8_t scancode, bool shift, bool caps_lock) {
    if (scancode >= sizeof(PLAIN)) {
        return 0;
    }
    const bool is_letter = PLAIN[scancode] >= 'a' && PLAIN[scancode] <= 'z';
    const bool upper = is_letter ? (shift != caps_lock) : shift;
    return upper ? SHIFTED[scancode] : PLAIN[scancode];
}
