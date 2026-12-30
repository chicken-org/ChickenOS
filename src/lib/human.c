/**
 * @file    src/lib/human.c
 * @brief   Uptime, byte-size and date formatting with integer maths.
 * @usage   Pure logic, covered by host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/lib/calendar.h>
#include <chicken/lib/format.h>
#include <chicken/lib/human.h>
#include <chicken/lib/string.h>

/* --- Private Helpers --- */

static size_t append_number(char* buffer, size_t size, uint64_t value, size_t width) {
    char digits[FORMAT_BUFFER_SIZE];
    format_uint(digits, sizeof(digits), value, 10, width);
    return str_append(buffer, size, digits);
}

/* --- Public API --- */

size_t format_uptime(char* buffer, size_t size, uint64_t seconds) {
    str_copy(buffer, size, "");
    append_number(buffer, size, seconds / 3600, 2);
    str_append(buffer, size, ":");
    append_number(buffer, size, (seconds / 60) % 60, 2);
    str_append(buffer, size, ":");
    return append_number(buffer, size, seconds % 60, 2);
}

size_t format_bytes_human(char* buffer, size_t size, uint64_t bytes) {
    static const char* const UNITS[] = {" B", " KiB", " MiB", " GiB", " TiB", " PiB", " EiB"};
    size_t unit = 0;
    while (bytes >= 1024 && unit + 1 < sizeof(UNITS) / sizeof(UNITS[0])) {
        bytes /= 1024;
        ++unit;
    }
    str_copy(buffer, size, "");
    append_number(buffer, size, bytes, 1);
    return str_append(buffer, size, UNITS[unit]);
}

void format_utc_time(char* buffer, size_t size, const utc_time_t* time) {
    str_copy(buffer, size, "");
    append_number(buffer, size, time->year, 4);
    str_append(buffer, size, "-");
    append_number(buffer, size, time->month, 2);
    str_append(buffer, size, "-");
    append_number(buffer, size, time->day, 2);
    str_append(buffer, size, " ");
    append_number(buffer, size, time->hour, 2);
    str_append(buffer, size, ":");
    append_number(buffer, size, time->minute, 2);
    str_append(buffer, size, ":");
    append_number(buffer, size, time->second, 2);
    str_append(buffer, size, " UTC");
}

bool format_utc(char* buffer, size_t size, int64_t timestamp) {
    utc_time_t time;
    if (!unix_to_utc(timestamp, &time)) {
        str_copy(buffer, size, "unknown");
        return false;
    }
    format_utc_time(buffer, size, &time);
    return true;
}
