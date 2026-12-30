/**
 * @file    include/chicken/drivers/serial.h
 * @brief   COM1 serial output.
 * @usage   Debug channel for the boot logger and panic handler.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_DRIVERS_SERIAL_H
#define CHICKEN_DRIVERS_SERIAL_H

#include <chicken/lib/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Set up COM1 at 38400 8N1. @return true if the loopback test passes. */
bool serial_init(void);
/** @brief @return true if serial_init() passed its loopback test. */
bool serial_is_ready(void);
/** @brief Send one character; '\n' is sent as CR LF. @param c Character. */
void serial_write_char(char c);
/** @brief Send a string. @param text NUL-terminated string. */
void serial_write(const char* text);

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_DRIVERS_SERIAL_H */
