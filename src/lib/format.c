/**
 * @file    src/lib/format.c
 * @brief   Integer formatting without printf.
 * @usage   Backs all numeric output in the kernel.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/lib/format.h>

/* --- Public API --- */

size_t format_uint(char* buffer, size_t size, uint64_t value, unsigned base,
                   size_t min_width) {
    static const char digits[] = "0123456789ABCDEF";
    char reversed[FORMAT_BUFFER_SIZE];
    size_t length = 0;

    if (size == 0) {
        return 0;
    }
    buffer[0] = '\0';
    if (base < 2 || base > 16 || min_width >= sizeof(reversed)) {
        return 0;
    }

    do {
        reversed[length++] = digits[value % base];
        value /= base;
    } while (value != 0);
    while (length < min_width) {
        reversed[length++] = '0';
    }

    if (length >= size) {
        return 0;
    }
    for (size_t i = 0; i < length; ++i) {
        buffer[i] = reversed[length - 1 - i];
    }
    buffer[length] = '\0';
    return length;
}
