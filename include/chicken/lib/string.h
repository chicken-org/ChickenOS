/**
 * @file    include/chicken/lib/string.h
 * @brief   Freestanding memory and string functions.
 * @usage   Used throughout the kernel; GCC may also emit calls to mem*.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_LIB_STRING_H
#define CHICKEN_LIB_STRING_H

#include <chicken/lib/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Copy non-overlapping memory. @param dest Target. @param src Source. @param count Bytes. @return dest. */
void* memcpy(void* dest, const void* src, size_t count);
/** @brief Fill memory. @param dest Target. @param value Byte value. @param count Bytes. @return dest. */
void* memset(void* dest, int value, size_t count);
/** @brief Copy possibly overlapping memory. @param dest Target. @param src Source. @param count Bytes. @return dest. */
void* memmove(void* dest, const void* src, size_t count);
/** @brief Compare memory. @param a First. @param b Second. @param count Bytes. @return <0, 0 or >0. */
int memcmp(const void* a, const void* b, size_t count);
/** @brief String length. @param text NUL-terminated string. @return Characters before the NUL. */
size_t strlen(const char* text);
/** @brief Compare strings. @param a First. @param b Second. @return <0, 0 or >0. */
int strcmp(const char* a, const char* b);
/** @brief Compare at most count characters. @param a First. @param b Second. @param count Limit. @return <0, 0 or >0. */
int strncmp(const char* a, const char* b, size_t count);
/**
 * @brief Copy a string into a bounded buffer, truncating if needed.
 * @param dest     Target, NUL-terminated whenever capacity > 0. May be NULL.
 * @param capacity Size of dest in bytes.
 * @param src      Source; NULL counts as empty.
 * @return Length of the string now in dest.
 */
size_t str_copy(char* dest, size_t capacity, const char* src);
/**
 * @brief Append to a bounded string, truncating if needed.
 * @param dest     NUL-terminated target. May be NULL.
 * @param capacity Size of dest in bytes.
 * @param src      Source; NULL counts as empty.
 * @return Length of the string now in dest.
 */
size_t str_append(char* dest, size_t capacity, const char* src);

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_LIB_STRING_H */
