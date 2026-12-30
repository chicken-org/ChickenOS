/**
 * @file    src/drivers/rtc_decode.c
 * @brief   BCD, 12-hour and century handling for the CMOS clock.
 * @usage   Pure logic, covered by host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/drivers/rtc_decode.h>

/* --- Internal Constants --- */

#define STATUS_B_24_HOUR 0x02
#define STATUS_B_BINARY 0x04
#define HOUR_PM 0x80

/* --- Private Helpers --- */

static bool decode_field(uint8_t value, bool binary, uint32_t* out) {
    if (binary) {
        *out = value;
        return true;
    }
    if ((value & 0x0F) > 9 || (value >> 4) > 9) {
        return false; /* not a BCD number */
    }
    *out = (uint32_t)(value >> 4) * 10 + (value & 0x0F);
    return true;
}

/* --- Public API --- */

bool rtc_decode(const rtc_raw_t* raw, utc_time_t* out) {
    if (raw == NULL || out == NULL) {
        return false;
    }
    const bool binary = (raw->status_b & STATUS_B_BINARY) != 0;
    const bool twelve_hour = (raw->status_b & STATUS_B_24_HOUR) == 0;
    /* In 12-hour mode the top bit of the hour is the PM flag, not a digit. */
    const bool pm = twelve_hour && (raw->hour & HOUR_PM) != 0;
    const uint8_t hour_bits = twelve_hour ? (uint8_t)(raw->hour & ~HOUR_PM) : raw->hour;

    uint32_t second, minute, hour, day, month, year, century;
    if (!decode_field(raw->second, binary, &second) ||
        !decode_field(raw->minute, binary, &minute) ||
        !decode_field(hour_bits, binary, &hour) || !decode_field(raw->day, binary, &day) ||
        !decode_field(raw->month, binary, &month) ||
        !decode_field(raw->year, binary, &year)) {
        return false;
    }
    if (twelve_hour) {
        if (hour < 1 || hour > 12) {
            return false;
        }
        hour = hour % 12 + (pm ? 12 : 0); /* 12 AM is 0, 12 PM is 12 */
    }
    /* Register 0x32 is a convention, not a guarantee: distrust odd values. */
    if (!decode_field(raw->century, binary, &century) || century < 20 || century > 99) {
        century = 20;
    }
    if (year > 99 || second > 59 || minute > 59 || hour > 23) {
        return false;
    }
    const uint32_t full_year = century * 100 + year;
    if (day < 1 || day > days_in_month(full_year, month)) {
        return false;
    }
    out->year = full_year;
    out->month = (uint8_t)month;
    out->day = (uint8_t)day;
    out->hour = (uint8_t)hour;
    out->minute = (uint8_t)minute;
    out->second = (uint8_t)second;
    return true;
}
