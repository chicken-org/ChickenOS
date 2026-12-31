/**
 * @file    tests/test_scancode.cpp
 * @brief   Tests for the set 1 key event decoder.
 * @usage   Part of `make test`.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/drivers/scancode.h>
#include <stddef.h>

#include "test.h"

namespace {

ScancodeDecoder decoder;
KeyEvent events[64];
size_t count;

template <size_t N>
void feed(const uint8_t (&bytes)[N]) {
    count = 0;
    for (uint8_t byte : bytes) {
        KeyEvent event;
        if (scancode_decode(&decoder, byte, &event) && count < 64) events[count++] = event;
    }
}

bool is(size_t i, KeyType type, char ascii, int modifiers) {
    return i < count && events[i].type == type && events[i].ascii == ascii &&
           events[i].modifiers == modifiers;
}

} // namespace

void test_scancode() {
    scancode_reset(&decoder);
    feed({0x1E, 0x9E, 0x1C, 0x0E, 0x0F});
    CHECK(count == 4 && is(0, KEY_CHAR, 'a', 0) && is(1, KEY_ENTER, 0, 0));
    CHECK(is(2, KEY_BACKSPACE, 0, 0) && is(3, KEY_TAB, 0, 0));
    feed({0x2A, 0x1E, 0xAA, 0x36, 0x02, 0xB6});
    CHECK(count == 2 && is(0, KEY_CHAR, 'A', KEY_MOD_SHIFT) && is(1, KEY_CHAR, '!', KEY_MOD_SHIFT));
    feed({0x3A, 0x3A, 0x3A, 0xBA, 0x1E}); // held Caps Lock toggles once
    CHECK(count == 1 && is(0, KEY_CHAR, 'A', 0));
    feed({0x3A, 0xBA, 0x1E});
    CHECK(is(0, KEY_CHAR, 'a', 0));

    // Real Shift held; the keyboard wraps each navigation key in fake shifts.
    const uint8_t keys[] = {0x48, 0x50, 0x47, 0x4F, 0x49, 0x51};
    const KeyType types[] = {KEY_UP, KEY_DOWN, KEY_HOME, KEY_END, KEY_PAGE_UP, KEY_PAGE_DOWN};
    const uint8_t shifts[] = {0x2A, 0x36};
    for (uint8_t shift : shifts) {
        for (size_t k = 0; k < 6; ++k) {
            scancode_reset(&decoder);
            feed({shift, 0xE0, static_cast<uint8_t>(shift | 0x80), 0xE0, keys[k], 0xE0,
                  static_cast<uint8_t>(keys[k] | 0x80), 0xE0, shift, 0x1E});
            CHECK(count == 2 && is(0, types[k], 0, KEY_MOD_SHIFT));
            CHECK(is(1, KEY_CHAR, 'A', KEY_MOD_SHIFT)); // still held afterwards
        }
    }
    scancode_reset(&decoder);
    feed({0xE0, 0x2A, 0xE0, 0x48, 0xE0, 0xC8, 0xE0, 0xAA, 0x1E}); // NumLock form
    CHECK(count == 2 && is(0, KEY_UP, 0, 0) && is(1, KEY_CHAR, 'a', 0));

    feed({0x1D, 0x26, 0x9D, 0x2E});
    CHECK(is(0, KEY_CHAR, 'l', KEY_MOD_CTRL) && is(1, KEY_CHAR, 'c', 0));
    feed({0xE0, 0x1D, 0x2E, 0xE0, 0x9D, 0x26});
    CHECK(is(0, KEY_CHAR, 'c', KEY_MOD_CTRL) && is(1, KEY_CHAR, 'l', 0));
    feed({0x38, 0x1E, 0xB8, 0xE0, 0x38, 0x1E, 0xE0, 0xB8, 0x1E});
    CHECK(is(0, KEY_CHAR, 'a', KEY_MOD_ALT) && is(1, KEY_CHAR, 'a', KEY_MOD_ALT));
    CHECK(is(2, KEY_CHAR, 'a', 0));
    feed({0xE0, 0x53, 0xE0, 0x47, 0xE0, 0x4F, 0xE0, 0x4B, 0xE0, 0x4D, 0xE0, 0x1C, 0xE0, 0x35});
    CHECK(count == 7 && is(0, KEY_DELETE, 0, 0) && is(1, KEY_HOME, 0, 0) && is(2, KEY_END, 0, 0));
    CHECK(is(3, KEY_LEFT, 0, 0) && is(4, KEY_RIGHT, 0, 0));
    CHECK(is(5, KEY_ENTER, 0, 0) && is(6, KEY_CHAR, '/', 0));
    feed({0xE1, 0x1D, 0x45, 0xE1, 0x9D, 0xC5, 0x1E}); // Pause leaks nothing
    CHECK(count == 1 && is(0, KEY_CHAR, 'a', 0));
    feed({0xE0, 0x5B, 0xFF, 0x00});
    CHECK(count == 0);

    scancode_reset(&decoder); // keypad, Num Lock on
    feed({0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E, 0x4F, 0x50, 0x51, 0x52, 0x53});
    const char digits[] = "789-456+1230.";
    CHECK(count == 13);
    for (size_t i = 0; i < 13; ++i) {
        CHECK(is(i, KEY_CHAR, digits[i], 0));
    }
    feed({0xC7, 0xD3}); // releases are silent
    CHECK(count == 0);
    feed({0x45, 0x45, 0xC5, 0x48, 0x4C, 0x52, 0x4A, 0x53}); // held key toggles once
    CHECK(count == 3 && is(0, KEY_UP, 0, 0) && is(1, KEY_CHAR, '-', 0));
    CHECK(is(2, KEY_DELETE, 0, 0));
    feed({0x2A, 0x48, 0xAA}); // Shift inverts: digits again
    CHECK(count == 1 && is(0, KEY_CHAR, '8', KEY_MOD_SHIFT));
    feed({0x45, 0xC5, 0x2A, 0x49, 0xAA});
    CHECK(count == 1 && is(0, KEY_PAGE_UP, 0, KEY_MOD_SHIFT));
}
