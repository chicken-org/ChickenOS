/**
 * @file    include/chicken/drivers/rtc.h
 * @brief   CMOS real-time clock.
 * @usage   Read by date and selftest.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_DRIVERS_RTC_H
#define CHICKEN_DRIVERS_RTC_H

#include <chicken/lib/calendar.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Read the clock. Assumes the firmware keeps it in UTC.
 * @param out Result, untouched on failure.
 * @return false if the chip stays busy, never settles or holds garbage.
 */
bool rtc_read(utc_time_t* out);

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_DRIVERS_RTC_H */
