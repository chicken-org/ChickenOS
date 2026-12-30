/**
 * @file    src/kernel/assert.cpp
 * @brief   Formats a failed assertion for Chicken Panic.
 * @usage   Reached only through CHICKEN_ASSERT.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/kernel/assert.h>
#include <chicken/kernel/panic.h>
#include <chicken/lib/format.h>

namespace {

/* --- Private Helpers --- */

char message[256];
size_t length = 0;

// Truncates instead of overflowing.
void append(const char* text) {
    while (*text != '\0' && length + 1 < sizeof(message)) {
        message[length++] = *text++;
    }
    message[length] = '\0';
}

} // namespace

/* --- Public API --- */

extern "C" void chicken_assert_fail(const char* expression, const char* file, int line) {
    char number[FORMAT_BUFFER_SIZE];
    format_uint(number, sizeof(number), static_cast<uint64_t>(line), 10, 1);
    length = 0;
    append("Assertion failed: ");
    append(expression);
    append("\n  at ");
    append(file);
    append(":");
    append(number);
    chicken::kernel::panic_message(message);
}
