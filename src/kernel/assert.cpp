/**
 * @file    src/kernel/assert.cpp
 * @brief   Formats a failed assertion for Chicken Panic.
 * @usage   Reached only through CHICKEN_ASSERT.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/kernel/assert.h>
#include <chicken/kernel/panic.h>
#include <chicken/lib/format.h>
#include <chicken/lib/string.h>

namespace {

/* --- Internal Constants --- */

char message[256];

} // namespace

/* --- Public API --- */

extern "C" void chicken_assert_fail(const char* expression, const char* file, int line) {
    char number[FORMAT_BUFFER_SIZE];
    format_uint(number, sizeof(number), static_cast<uint64_t>(line), 10, 1);
    str_copy(message, sizeof(message), "Assertion failed: ");
    const char* const parts[] = {expression, "\n  at ", file, ":", number};
    for (const char* part : parts) {
        str_append(message, sizeof(message), part);
    }
    chicken::kernel::panic_message(message);
}
