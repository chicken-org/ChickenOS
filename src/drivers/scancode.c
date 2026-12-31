/**
 * @file    src/drivers/scancode.c
 * @brief   Set 1 state machine: modifiers, E0 keys and Pause.
 * @usage   Contains no port I/O.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/drivers/keymap.h>
#include <chicken/drivers/scancode.h>

/* --- Internal Constants --- */

#define RELEASE_BIT 0x80
#define CODE_ESC 0x01
#define PREFIX_EXTENDED 0xE0
#define PREFIX_PAUSE 0xE1 /* E1 1D 45, then E1 9D C5 */
#define CODE_LEFT_SHIFT 0x2A
#define CODE_RIGHT_SHIFT 0x36
#define CODE_CTRL 0x1D /* right Ctrl when extended */
#define CODE_ALT 0x38  /* right Alt when extended */
#define CODE_CAPS_LOCK 0x3A
#define CODE_ENTER 0x1C
#define CODE_SLASH 0x35
#define CODE_NUM_LOCK 0x45
#define KEYPAD_FIRST 0x47 /* keypad 7 */
#define KEYPAD_LAST 0x53  /* keypad . */

/* --- Private Helpers --- */

static bool emit(const ScancodeDecoder* d, KeyType type, char ascii, KeyEvent* out) {
    out->type = (uint8_t)type;
    out->ascii = ascii;
    out->modifiers = (uint8_t)(((d->left_shift || d->right_shift) ? KEY_MOD_SHIFT : 0) |
                               ((d->left_ctrl || d->right_ctrl) ? KEY_MOD_CTRL : 0) |
                               ((d->left_alt || d->right_alt) ? KEY_MOD_ALT : 0));
    return true;
}

static bool decode_extended(ScancodeDecoder* d, uint8_t key, bool pressed, KeyEvent* out) {
    KeyType type;
    switch (key) {
        /* "Fake shifts" wrap navigation keys. Acting on them would release a
         * Shift the user is still holding, so they are ignored. */
        case CODE_LEFT_SHIFT:
        case CODE_RIGHT_SHIFT: return false;
        case CODE_CTRL: d->right_ctrl = pressed; return false;
        case CODE_ALT: d->right_alt = pressed; return false;
        case CODE_ENTER: type = KEY_ENTER; break;
        case CODE_SLASH: return pressed && emit(d, KEY_CHAR, '/', out);
        case 0x47: type = KEY_HOME; break;
        case 0x48: type = KEY_UP; break;
        case 0x49: type = KEY_PAGE_UP; break;
        case 0x4B: type = KEY_LEFT; break;
        case 0x4D: type = KEY_RIGHT; break;
        case 0x4F: type = KEY_END; break;
        case 0x50: type = KEY_DOWN; break;
        case 0x51: type = KEY_PAGE_DOWN; break;
        case 0x53: type = KEY_DELETE; break;
        default: return false;
    }
    return pressed && emit(d, type, 0, out);
}

/* Without E0 these codes are the numeric keypad. Num Lock picks digits or
 * navigation, and Shift inverts it, as on any PC. */
static bool decode_keypad(const ScancodeDecoder* d, uint8_t key, KeyEvent* out) {
    static const char characters[] = "789-456+1230.";
    /* KEY_CHAR marks a position with no navigation meaning. */
    static const uint8_t navigation[] = {
        KEY_HOME, KEY_UP,  KEY_PAGE_UP, KEY_CHAR, KEY_LEFT,      KEY_CHAR, KEY_RIGHT,
        KEY_CHAR, KEY_END, KEY_DOWN,    KEY_PAGE_DOWN, KEY_CHAR, KEY_DELETE};
    _Static_assert(sizeof(navigation) == KEYPAD_LAST - KEYPAD_FIRST + 1, "one per key");
    const int index = key - KEYPAD_FIRST;
    const char c = characters[index];
    if (c == '-' || c == '+') {
        return emit(d, KEY_CHAR, c, out);
    }
    const bool shift = d->left_shift || d->right_shift;
    if (d->num_lock_off == shift) {
        return emit(d, KEY_CHAR, c, out);
    }
    /* Keypad 5 and 0 (Insert) do nothing when navigating. */
    return navigation[index] != KEY_CHAR &&
           emit(d, (KeyType)navigation[index], 0, out);
}

/* --- Public API --- */

const char* key_type_name(uint8_t type) {
    static const char* const names[] = {
        "KEY_CHAR",      "KEY_ENTER",     "KEY_BACKSPACE", "KEY_TAB",   "KEY_DELETE",
        "KEY_UP",        "KEY_DOWN",      "KEY_LEFT",      "KEY_RIGHT", "KEY_HOME",
        "KEY_END",       "KEY_PAGE_UP",   "KEY_PAGE_DOWN", "KEY_ESC"};
    _Static_assert(sizeof(names) / sizeof(names[0]) == KEY_ESC + 1, "name per key");
    return type <= KEY_ESC ? names[type] : "KEY_?";
}

void scancode_reset(ScancodeDecoder* decoder) { *decoder = (ScancodeDecoder){0}; }

bool scancode_decode(ScancodeDecoder* d, uint8_t code, KeyEvent* out) {
    if (d->skip > 0) {
        --d->skip;
        return false;
    }
    if (code == PREFIX_PAUSE) {
        d->skip = 2;
        d->extended = false;
        return false;
    }
    if (code == PREFIX_EXTENDED) {
        d->extended = true;
        return false;
    }

    const bool pressed = (code & RELEASE_BIT) == 0;
    const uint8_t key = code & (uint8_t)~RELEASE_BIT;
    if (d->extended) {
        d->extended = false;
        return decode_extended(d, key, pressed, out);
    }

    switch (key) {
        case CODE_LEFT_SHIFT: d->left_shift = pressed; return false;
        case CODE_RIGHT_SHIFT: d->right_shift = pressed; return false;
        case CODE_CTRL: d->left_ctrl = pressed; return false;
        case CODE_ALT: d->left_alt = pressed; return false;
        case CODE_CAPS_LOCK:
            if (pressed && !d->caps_held) {
                d->caps_lock = !d->caps_lock; /* once, not on auto-repeat */
            }
            d->caps_held = pressed;
            return false;
        case CODE_NUM_LOCK:
            if (pressed && !d->num_held) {
                d->num_lock_off = !d->num_lock_off;
            }
            d->num_held = pressed;
            return false;
        default: break;
    }
    if (!pressed) {
        return false;
    }
    if (key == CODE_ESC) {
        return emit(d, KEY_ESC, 0, out);
    }
    if (key >= KEYPAD_FIRST && key <= KEYPAD_LAST) {
        return decode_keypad(d, key, out);
    }
    const char c = keymap_translate(key, d->left_shift || d->right_shift, d->caps_lock);
    switch (c) {
        case 0: return false;
        case '\n': return emit(d, KEY_ENTER, 0, out);
        case '\b': return emit(d, KEY_BACKSPACE, 0, out);
        case '\t': return emit(d, KEY_TAB, 0, out);
        default: return emit(d, KEY_CHAR, c, out);
    }
}
