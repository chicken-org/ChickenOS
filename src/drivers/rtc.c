/**
 * @file    src/drivers/rtc.c
 * @brief   Tear-free reads of the CMOS clock.
 * @usage   Polled; no interrupt handler touches these ports.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/drivers/port_io.h>
#include <chicken/drivers/rtc.h>
#include <chicken/drivers/rtc_decode.h>
#include <chicken/lib/string.h>

/* --- Internal Constants --- */

#define CMOS_INDEX 0x70
#define CMOS_DATA 0x71
#define REG_SECONDS 0x00
#define REG_MINUTES 0x02
#define REG_HOURS 0x04
#define REG_DAY 0x07
#define REG_MONTH 0x08
#define REG_YEAR 0x09
#define REG_STATUS_A 0x0A
#define REG_STATUS_B 0x0B
#define REG_CENTURY 0x32
#define STATUS_A_UPDATING 0x80
#define UPDATE_SPIN_LIMIT 10000 /* an update lasts about 2 ms */
#define SNAPSHOT_ATTEMPTS 5

/* --- Private Helpers --- */

static uint8_t cmos_read(uint8_t reg) {
    /* Bit 7 of the index port disables NMI. This kernel never does that, and
     * reg is below 0x80, so every write leaves NMI enabled. */
    outb(CMOS_INDEX, reg);
    io_wait();
    return inb(CMOS_DATA);
}

static bool wait_for_update_end(void) {
    for (int i = 0; i < UPDATE_SPIN_LIMIT; ++i) {
        if ((cmos_read(REG_STATUS_A) & STATUS_A_UPDATING) == 0) {
            return true;
        }
        io_wait();
    }
    return false; /* also the outcome with no chip: the bus reads 0xFF */
}

static bool snapshot(rtc_raw_t* raw) {
    if (!wait_for_update_end()) {
        return false;
    }
    raw->second = cmos_read(REG_SECONDS);
    raw->minute = cmos_read(REG_MINUTES);
    raw->hour = cmos_read(REG_HOURS);
    raw->day = cmos_read(REG_DAY);
    raw->month = cmos_read(REG_MONTH);
    raw->year = cmos_read(REG_YEAR);
    raw->century = cmos_read(REG_CENTURY);
    raw->status_b = cmos_read(REG_STATUS_B);
    return true;
}

/* --- Public API --- */

bool rtc_read(utc_time_t* out) {
    rtc_raw_t previous;
    rtc_raw_t current;
    if (!snapshot(&previous)) {
        return false;
    }
    /* Two equal snapshots rule out a rollover between registers. */
    for (int attempt = 0; attempt < SNAPSHOT_ATTEMPTS; ++attempt) {
        if (!snapshot(&current)) {
            return false;
        }
        if (memcmp(&previous, &current, sizeof(current)) == 0) {
            return rtc_decode(&current, out);
        }
        previous = current;
    }
    return false;
}
