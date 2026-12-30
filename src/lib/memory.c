/**
 * @file    src/lib/memory.c
 * @brief   memcpy, memset, memmove and memcmp.
 * @usage   Linked into the kernel in place of a C library.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/lib/string.h>

/* --- Public API --- */

void* memcpy(void* dest, const void* src, size_t count) {
    uint8_t* out = (uint8_t*)dest;
    const uint8_t* in = (const uint8_t*)src;
    for (size_t i = 0; i < count; ++i) {
        out[i] = in[i];
    }
    return dest;
}

void* memset(void* dest, int value, size_t count) {
    uint8_t* out = (uint8_t*)dest;
    for (size_t i = 0; i < count; ++i) {
        out[i] = (uint8_t)value;
    }
    return dest;
}

void* memmove(void* dest, const void* src, size_t count) {
    uint8_t* out = (uint8_t*)dest;
    const uint8_t* in = (const uint8_t*)src;
    if (out <= in) {
        return memcpy(dest, src, count);
    }
    /* Copy backwards so the overlapping tail is read before it is written. */
    while (count > 0) {
        --count;
        out[count] = in[count];
    }
    return dest;
}

int memcmp(const void* a, const void* b, size_t count) {
    const uint8_t* left = (const uint8_t*)a;
    const uint8_t* right = (const uint8_t*)b;
    for (size_t i = 0; i < count; ++i) {
        if (left[i] != right[i]) {
            return left[i] - right[i];
        }
    }
    return 0;
}
