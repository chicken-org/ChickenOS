/**
 * @file    include/chicken/drivers/rtc_decode.h
 * @brief   Raw CMOS clock registers to a checked time.
 * @usage   Hardware independent; used by rtc.c and host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_DRIVERS_RTC_DECODE_H
#define CHICKEN_DRIVERS_RTC_DECODE_H

#include <chicken/lib/calendar.h>
#include <chicken/lib/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief One snapshot of the clock registers, exactly as read. */
typedef struct {
    uint8_t second, minute, hour, day, month, year;
    uint8_t century;  /**< Register 0x32; 0 if unimplemented. */
    uint8_t status_b; /**< Bit 1: 24-hour mode. Bit 2: binary mode. */
} rtc_raw_t;

/**
 * @brief Decode and validate a snapshot.
 * A missing or implausible century register means 2000 + year.
 * @param raw Registers. @param out Result, untouched on failure.
 * @return false if any field is malformed or out of range.
 */
bool rtc_decode(const rtc_raw_t* raw, utc_time_t* out);

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_DRIVERS_RTC_DECODE_H */
