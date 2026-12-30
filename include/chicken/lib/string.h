/**
 * @file    include/chicken/lib/string.h
 * @brief   Freestanding memory and string functions.
 * @usage   Used throughout the kernel; GCC may also emit calls to mem*.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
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

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_LIB_STRING_H */
