/**
 * @file    include/chicken/drivers/keymap.h
 * @brief   US QWERTY scancode set 1 translation.
 * @usage   Used by the PS/2 keyboard driver.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_DRIVERS_KEYMAP_H
#define CHICKEN_DRIVERS_KEYMAP_H

#include <chicken/lib/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Translate a make code to ASCII.
 * @param scancode  Set 1 make code.
 * @param shift     Either Shift key is held.
 * @param caps_lock Caps Lock is on (affects letters only).
 * @return The character, or 0 for keys without one.
 */
char keymap_translate(uint8_t scancode, bool shift, bool caps_lock);

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_DRIVERS_KEYMAP_H */
