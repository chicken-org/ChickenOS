/**
 * @file    src/lib/string.c
 * @brief   String length, comparison and bounded copying.
 * @usage   Used by the shell and text output.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/lib/string.h>

/* --- Public API --- */

size_t strlen(const char* text) {
    size_t length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    return length;
}

int strcmp(const char* a, const char* b) {
    while (*a != '\0' && *a == *b) {
        ++a;
        ++b;
    }
    return (uint8_t)*a - (uint8_t)*b;
}

int strncmp(const char* a, const char* b, size_t count) {
    for (; count > 0; --count, ++a, ++b) {
        if (*a != *b || *a == '\0') {
            return (uint8_t)*a - (uint8_t)*b;
        }
    }
    return 0;
}

size_t str_copy(char* dest, size_t capacity, const char* src) {
    if (dest == NULL || capacity == 0) {
        return 0;
    }
    size_t length = 0;
    while (src != NULL && src[length] != '\0' && length + 1 < capacity) {
        dest[length] = src[length];
        ++length;
    }
    dest[length] = '\0';
    return length;
}

size_t str_append(char* dest, size_t capacity, const char* src) {
    if (dest == NULL || capacity == 0) {
        return 0;
    }
    size_t length = 0;
    /* Bounded scan: never read past a buffer that lacks a NUL. */
    while (length < capacity && dest[length] != '\0') {
        ++length;
    }
    if (length == capacity) {
        dest[capacity - 1] = '\0';
        return capacity - 1;
    }
    return length + str_copy(dest + length, capacity - length, src);
}
