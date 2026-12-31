/**
 * @file    include/chicken/drivers/scancode.h
 * @brief   Hardware-independent PS/2 set 1 decoding into key events.
 * @usage   The keyboard driver feeds it bytes; host tests do too.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_DRIVERS_SCANCODE_H
#define CHICKEN_DRIVERS_SCANCODE_H

#include <chicken/lib/types.h>

#ifdef __cplusplus
extern "C" {
#endif

#define KEY_MOD_SHIFT 0x01 /**< Either Shift is held. */
#define KEY_MOD_CTRL 0x02  /**< Either Ctrl is held. */
#define KEY_MOD_ALT 0x04   /**< Either Alt is held. */

/** @brief Kind of key press. */
typedef enum {
    KEY_CHAR, KEY_ENTER, KEY_BACKSPACE, KEY_TAB, KEY_DELETE, KEY_UP, KEY_DOWN,
    KEY_LEFT, KEY_RIGHT, KEY_HOME, KEY_END, KEY_PAGE_UP, KEY_PAGE_DOWN, KEY_ESC
} KeyType;

/** @brief One key press. Releases and bare modifiers produce no event. */
typedef struct {
    uint8_t type;      /**< A KeyType. */
    char ascii;        /**< Character for KEY_CHAR, else 0. */
    uint8_t modifiers; /**< KEY_MOD_* bits. */
} KeyEvent;

/** @brief Decoder state; zero it or call scancode_reset(). */
typedef struct {
    bool left_shift, right_shift, left_ctrl, right_ctrl, left_alt, right_alt;
    bool caps_lock, caps_held, extended;
    bool num_lock_off, num_held; /**< Num Lock starts on, so zero means on. */
    uint8_t skip; /**< Bytes left in a Pause sequence. */
} ScancodeDecoder;

/** @brief @param type A KeyType. @return Its enumerator name, or "KEY_?". */
const char* key_type_name(uint8_t type);
/** @brief Forget all held keys. @param decoder State. */
void scancode_reset(ScancodeDecoder* decoder);
/** @brief Consume one byte. @param decoder State. @param code Byte. @param out Event. @return true if out was filled. */
bool scancode_decode(ScancodeDecoder* decoder, uint8_t code, KeyEvent* out);

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_DRIVERS_SCANCODE_H */
