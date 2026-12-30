/**
 * @file    tests/test_string.cpp
 * @brief   Tests for the freestanding string and memory functions.
 * @usage   Built with -Dmemcpy=ck_memcpy and friends.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/lib/string.h>
#include <stdlib.h>

#include "test.h"

namespace {

// Exact-size heap blocks let ASan catch any access past either end.
void check_moves(size_t size, size_t from, size_t to, size_t count) {
    auto* actual = static_cast<unsigned char*>(malloc(size));
    unsigned char expected[128], copy[128];
    for (size_t i = 0; i < size; ++i) {
        actual[i] = expected[i] = static_cast<unsigned char>(i * 7 + 1);
    }
    for (size_t i = 0; i < count; ++i) copy[i] = expected[from + i];
    for (size_t i = 0; i < count; ++i) expected[to + i] = copy[i];
    memmove(actual + to, actual + from, count);
    CHECK(memcmp(actual, expected, size) == 0);
    free(actual);
}

} // namespace

void test_string_and_memory() {
    // Every alignment and overlap direction, spanning several words.
    for (size_t from = 0; from < 10; ++from) {
        for (size_t to = 0; to < 10; ++to) {
            for (size_t count = 0; count <= 40; ++count) {
                const size_t end = (from > to ? from : to) + count;
                check_moves(end == 0 ? 1 : end, from, to, count);
            }
        }
    }
    for (size_t offset = 0; offset < 9; ++offset) {
        for (size_t count = 0; count <= 33; ++count) {
            auto* block = static_cast<unsigned char*>(malloc(offset + count + 1));
            block[offset + count] = 0x5A;
            memset(block + offset, 0x1AB, count); // value is truncated to 0xAB
            bool filled = true;
            for (size_t i = 0; i < count; ++i) filled &= block[offset + i] == 0xAB;
            CHECK(filled);
            CHECK(block[offset + count] == 0x5A);
            free(block);
        }
    }
    CHECK(strlen("") == 0);
    CHECK(strlen("cluck") == 5);
    CHECK(strcmp("a", "a") == 0);
    CHECK(strcmp("a", "b") < 0);
    CHECK(strcmp("\x80", "a") > 0); // compared as unsigned
    CHECK(strncmp("abc", "abd", 2) == 0);
    CHECK(strncmp("abc", "abd", 3) < 0);
    CHECK(strncmp("a", "a", 100) == 0);
    CHECK(strncmp("x", "y", 0) == 0);
}
