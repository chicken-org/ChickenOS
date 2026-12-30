/**
 * @file    tests/test_format.cpp
 * @brief   Tests for number formatting and the keyboard layout.
 * @usage   Part of `make test`.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/drivers/keymap.h>
#include <chicken/lib/format.h>
#include <chicken/lib/string.h>

#include "test.h"

void test_format_and_keymap() {
    char out[FORMAT_BUFFER_SIZE];
    CHECK(format_uint(out, sizeof(out), 0, 10, 1) == 1 && strcmp(out, "0") == 0);
    CHECK(format_uint(out, sizeof(out), 5, 2, 1) == 3 && strcmp(out, "101") == 0);
    CHECK(format_uint(out, sizeof(out), 255, 16, 4) == 4 && strcmp(out, "00FF") == 0);
    CHECK(format_uint(out, sizeof(out), UINT64_MAX, 10, 1) == 20 &&
          strcmp(out, "18446744073709551615") == 0);
    CHECK(format_uint(out, sizeof(out), UINT64_MAX, 2, 1) == 64);
    CHECK(format_uint(out, sizeof(out), 0xFFFFFFFF80000000ULL, 16, 16) == 16 &&
          strcmp(out, "FFFFFFFF80000000") == 0);
    CHECK(format_uint(out, 3, 1000, 10, 1) == 0 && out[0] == '\0'); // too small
    CHECK(format_uint(out, 0, 1, 10, 1) == 0);
    CHECK(format_uint(out, sizeof(out), 1, 1, 1) == 0);
    CHECK(format_uint(out, sizeof(out), 1, 17, 1) == 0);
    CHECK(format_uint(out, sizeof(out), 1, 10, 65) == 0);

    CHECK(keymap_translate(0x1E, false, false) == 'a');
    CHECK(keymap_translate(0x1E, true, false) == 'A');
    CHECK(keymap_translate(0x1E, false, true) == 'A');
    CHECK(keymap_translate(0x1E, true, true) == 'a');
    CHECK(keymap_translate(0x02, false, true) == '1'); // Caps skips digits
    CHECK(keymap_translate(0x02, true, false) == '!');
    CHECK(keymap_translate(0x39, false, false) == ' ');
    CHECK(keymap_translate(0x01, false, false) == 0);
    CHECK(keymap_translate(0xFF, true, true) == 0);
}
