/**
 * @file    include/chicken/lib/calendar.h
 * @brief   Unix time to UTC calendar date.
 * @usage   Used to show the boot date in info.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#ifndef CHICKEN_LIB_CALENDAR_H
#define CHICKEN_LIB_CALENDAR_H

#include <chicken/lib/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief A broken-down UTC time. */
typedef struct {
    uint32_t year;  /**< 1970 to 9999. */
    uint8_t month;  /**< 1 to 12. */
    uint8_t day;    /**< 1 to 31. */
    uint8_t hour;   /**< 0 to 23. */
    uint8_t minute; /**< 0 to 59. */
    uint8_t second; /**< 0 to 59. */
} utc_time_t;

/** @brief Gregorian leap year rule. @param year Year. @return true if leap. */
bool is_leap_year(uint32_t year);
/**
 * @brief Convert seconds since 1970-01-01 00:00:00 UTC.
 * @param timestamp Unix time. @param out Result, untouched on failure.
 * @return false if out is NULL, or the time is before 1970 or after year 9999.
 */
bool unix_to_utc(int64_t timestamp, utc_time_t* out);

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_LIB_CALENDAR_H */
