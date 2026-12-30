/**
 * @file    include/chicken/lib/human.h
 * @brief   Durations, sizes and dates as readable text.
 * @usage   Used by the status bar, uptime, date, info and memmap.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_LIB_HUMAN_H
#define CHICKEN_LIB_HUMAN_H

#include <chicken/lib/calendar.h>
#include <chicken/lib/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Buffer size that fits any result from this header. */
#define HUMAN_BUFFER_SIZE 32

/**
 * @brief Write seconds as HH:MM:SS; hours grow past two digits as needed.
 * @param buffer Output, truncated to fit and NUL-terminated when size > 0.
 * @param size Capacity. @param seconds Duration.
 * @return Characters stored.
 */
size_t format_uptime(char* buffer, size_t size, uint64_t seconds);
/**
 * @brief Write a byte count with the largest binary unit, rounded down.
 * @param buffer Output, truncated to fit and NUL-terminated when size > 0.
 * @param size Capacity. @param bytes Count.
 * @return Characters stored.
 */
size_t format_bytes_human(char* buffer, size_t size, uint64_t bytes);
/** @brief Write a broken-down time like format_utc(). @param buffer Output. @param size Capacity. @param time Valid time. */
void format_utc_time(char* buffer, size_t size, const utc_time_t* time);
/**
 * @brief Write a Unix time as "YYYY-MM-DD HH:MM:SS UTC".
 * @param buffer Output, truncated to fit and NUL-terminated when size > 0.
 * @param size Capacity. @param timestamp Unix time.
 * @return false (and "unknown" in buffer) if the time cannot be converted.
 */
bool format_utc(char* buffer, size_t size, int64_t timestamp);

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_LIB_HUMAN_H */
