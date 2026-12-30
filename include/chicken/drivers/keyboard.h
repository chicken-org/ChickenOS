/**
 * @file    include/chicken/drivers/keyboard.h
 * @brief   PS/2 keyboard input.
 * @usage   IRQ1 queues key events that the shell drains.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_DRIVERS_KEYBOARD_H
#define CHICKEN_DRIVERS_KEYBOARD_H

#include <chicken/drivers/scancode.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Result of keyboard_init(). */
typedef enum {
    KEYBOARD_OK,       /**< Fully initialised. */
    KEYBOARD_DEGRADED, /**< Usable, but an optional step was rejected. */
    KEYBOARD_ABSENT    /**< No controller responds. */
} keyboard_status_t;

/** @brief Initialise the controller and unmask IRQ1. @return Status. */
keyboard_status_t keyboard_init(void);
/** @brief @return What keyboard_init() reported; KEYBOARD_ABSENT before it ran. */
keyboard_status_t keyboard_status(void);
/** @brief IRQ1 handler: read one byte and queue any event. */
void keyboard_handle_irq(void);
/** @brief Take one queued event (single consumer). @param out Destination. @return false if empty. */
bool keyboard_try_read_event(KeyEvent* out);

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_DRIVERS_KEYBOARD_H */
