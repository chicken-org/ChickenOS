/**
 * @file    include/chicken/drivers/ps2.h
 * @brief   Intel 8042 PS/2 controller.
 * @usage   Initialised by the keyboard driver; the mouse will share it in v0.3.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_DRIVERS_PS2_H
#define CHICKEN_DRIVERS_PS2_H

#include <chicken/lib/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Result of ps2_init(). */
typedef enum {
    PS2_OK,       /**< Every step succeeded. */
    PS2_DEGRADED, /**< A step was rejected or timed out; input may still work. */
    PS2_ABSENT    /**< No controller. */
} ps2_status_t;

/** @brief Configure port 1 for a set-1-translated keyboard. @return Status. */
ps2_status_t ps2_init(void);
/** @brief Fetch a pending keyboard byte. @param out Destination. @return false if none or from port 2. */
bool ps2_read_keyboard_byte(uint8_t* out);
/** @brief Pulse the CPU reset line through the 8042. Returns only if that had no effect. */
void ps2_pulse_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_DRIVERS_PS2_H */
