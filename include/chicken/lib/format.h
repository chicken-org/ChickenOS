/**
 * @file    include/chicken/lib/format.h
 * @brief   Bounds-checked integer to text conversion.
 * @usage   Used by the console, logger and panic screen.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_LIB_FORMAT_H
#define CHICKEN_LIB_FORMAT_H

#include <chicken/lib/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Buffer size that fits any 64-bit value in base 10 or 16. */
#define FORMAT_BUFFER_SIZE 65

/**
 * @brief Write an unsigned value as text, zero padded.
 * @param buffer    Output buffer, always NUL-terminated when size > 0.
 * @param size      Capacity of buffer in bytes.
 * @param value     Number to convert.
 * @param base      Radix from 2 to 16.
 * @param min_width Minimum digit count.
 * @return Characters written, or 0 if the result does not fit or base is invalid.
 */
size_t format_uint(char* buffer, size_t size, uint64_t value, unsigned base,
                   size_t min_width);

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_LIB_FORMAT_H */
