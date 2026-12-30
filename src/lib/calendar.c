/**
 * @file    src/lib/calendar.c
 * @brief   Proleptic Gregorian date conversion.
 * @usage   Pure logic, covered by host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/lib/calendar.h>

/* --- Internal Constants --- */

#define SECONDS_PER_DAY 86400
#define LAST_SUPPORTED 253402300799LL /* 9999-12-31 23:59:59 */

/* --- Public API --- */

bool is_leap_year(uint32_t year) {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

bool timestamp_add(int64_t base, uint64_t seconds, int64_t* out) {
    /* The unsigned difference is the exact headroom, even for a negative base. */
    if (out == NULL || seconds > (uint64_t)INT64_MAX - (uint64_t)base) {
        return false;
    }
    *out = (int64_t)((uint64_t)base + seconds);
    return true;
}

uint8_t days_in_month(uint32_t year, uint32_t month) {
    static const uint8_t days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) {
        return 0;
    }
    return (uint8_t)(days[month - 1] + (month == 2 && is_leap_year(year) ? 1 : 0));
}

bool unix_to_utc(int64_t timestamp, utc_time_t* out) {
    if (out == NULL || timestamp < 0 || timestamp > LAST_SUPPORTED) {
        return false;
    }
    const uint32_t clock = (uint32_t)(timestamp % SECONDS_PER_DAY);
    /*
     * Count from 0000-03-01 so that the leap day is the last day of a year,
     * then split into 400-year eras of 146097 days.
     */
    const uint64_t days = (uint64_t)(timestamp / SECONDS_PER_DAY) + 719468;
    const uint64_t era = days / 146097;
    const uint32_t doe = (uint32_t)(days - era * 146097);
    const uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const uint32_t shifted = (5 * doy + 2) / 153; /* 0 is March */
    const uint32_t month = shifted < 10 ? shifted + 3 : shifted - 9;

    out->year = (uint32_t)(yoe + era * 400) + (month <= 2 ? 1 : 0);
    out->month = (uint8_t)month;
    out->day = (uint8_t)(doy - (153 * shifted + 2) / 5 + 1);
    out->hour = (uint8_t)(clock / 3600);
    out->minute = (uint8_t)((clock / 60) % 60);
    out->second = (uint8_t)(clock % 60);
    return true;
}
