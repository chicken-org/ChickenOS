/**
 * @file    src/lib/memory.c
 * @brief   memcpy, memset, memmove and memcmp.
 * @usage   Linked into the kernel in place of a C library.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/lib/string.h>

/* --- Internal Constants --- */

/* may_alias: word access to arbitrary buffers must not break aliasing rules. */
typedef uint64_t __attribute__((__may_alias__)) word_t;
#define WORD_MASK (sizeof(word_t) - 1)

/* --- Private Helpers --- */

/* Word copies are possible only if both pointers reach alignment together. */
static bool same_alignment(const void* a, const void* b) {
    return (((uintptr_t)a ^ (uintptr_t)b) & WORD_MASK) == 0;
}

/* --- Public API --- */

void* memcpy(void* dest, const void* src, size_t count) {
    uint8_t* out = (uint8_t*)dest;
    const uint8_t* in = (const uint8_t*)src;
    if (same_alignment(out, in)) {
        for (; count > 0 && ((uintptr_t)out & WORD_MASK) != 0; --count) {
            *out++ = *in++;
        }
        for (; count >= sizeof(word_t); count -= sizeof(word_t)) {
            *(word_t*)out = *(const word_t*)in;
            out += sizeof(word_t);
            in += sizeof(word_t);
        }
    }
    for (; count > 0; --count) {
        *out++ = *in++;
    }
    return dest;
}

void* memset(void* dest, int value, size_t count) {
    uint8_t* out = (uint8_t*)dest;
    const uint8_t byte = (uint8_t)value;
    const word_t pattern = 0x0101010101010101ULL * byte;
    for (; count > 0 && ((uintptr_t)out & WORD_MASK) != 0; --count) {
        *out++ = byte;
    }
    for (; count >= sizeof(word_t); count -= sizeof(word_t)) {
        *(word_t*)out = pattern;
        out += sizeof(word_t);
    }
    for (; count > 0; --count) {
        *out++ = byte;
    }
    return dest;
}

void* memmove(void* dest, const void* src, size_t count) {
    if ((uintptr_t)dest <= (uintptr_t)src) {
        return memcpy(dest, src, count); /* forward copy is safe here */
    }
    /* Copy backwards so the overlapping tail is read before it is written. */
    uint8_t* out = (uint8_t*)dest + count;
    const uint8_t* in = (const uint8_t*)src + count;
    if (same_alignment(out, in)) {
        for (; count > 0 && ((uintptr_t)out & WORD_MASK) != 0; --count) {
            *--out = *--in;
        }
        for (; count >= sizeof(word_t); count -= sizeof(word_t)) {
            out -= sizeof(word_t);
            in -= sizeof(word_t);
            *(word_t*)out = *(const word_t*)in;
        }
    }
    for (; count > 0; --count) {
        *--out = *--in;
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
