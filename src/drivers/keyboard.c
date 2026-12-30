/**
 * @file    src/drivers/keyboard.c
 * @brief   PS/2 keyboard state machine and ring buffer.
 * @usage   Assumes the controller translates to scancode set 1 (BIOS default).
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/drivers/keyboard.h>
#include <chicken/drivers/keymap.h>
#include <chicken/drivers/pic.h>
#include <chicken/drivers/ps2.h>

/* --- Internal Constants --- */

#define RELEASE_BIT 0x80
#define PREFIX_EXTENDED 0xE0
#define PREFIX_PAUSE 0xE1
#define KEY_LEFT_SHIFT 0x2A
#define KEY_RIGHT_SHIFT 0x36
#define KEY_CAPS_LOCK 0x3A
#define KEY_ENTER 0x1C
#define KEY_SLASH 0x35
#define BUFFER_SIZE 128 /* power of two so indices can be masked */

static volatile char buffer[BUFFER_SIZE];
static volatile uint32_t head = 0; /* written only by the IRQ */
static volatile uint32_t tail = 0; /* written only by the reader */
static bool left_shift = false;
static bool right_shift = false;
static bool caps_lock = false;
static bool caps_held = false;
static bool extended = false;
static int skip_bytes = 0;

/* --- Private Helpers --- */

static void push(char c) {
    if (head - tail < BUFFER_SIZE) { /* drop input when full */
        buffer[head % BUFFER_SIZE] = c;
        ++head;
    }
}

static void process(uint8_t code) {
    if (skip_bytes > 0) {
        --skip_bytes;
        return;
    }
    if (code == PREFIX_PAUSE) {
        skip_bytes = 2;
        return;
    }
    if (code == PREFIX_EXTENDED) {
        extended = true;
        return;
    }

    const bool released = (code & RELEASE_BIT) != 0;
    const uint8_t key = code & (uint8_t)~RELEASE_BIT;

    if (extended) {
        extended = false;
        /* Only keypad Enter and keypad / type text; this also ignores the
         * fake shift codes that surround navigation keys. */
        if (!released && (key == KEY_ENTER || key == KEY_SLASH)) {
            push(key == KEY_ENTER ? '\n' : '/');
        }
        return;
    }

    if (key == KEY_LEFT_SHIFT) {
        left_shift = !released;
    } else if (key == KEY_RIGHT_SHIFT) {
        right_shift = !released;
    } else if (key == KEY_CAPS_LOCK) {
        if (!released && !caps_held) {
            caps_lock = !caps_lock; /* toggle once, not on auto-repeat */
        }
        caps_held = !released;
    } else if (!released) {
        const char c = keymap_translate(key, left_shift || right_shift, caps_lock);
        if (c != 0) {
            push(c);
        }
    }
}

/* --- Public API --- */

keyboard_status_t keyboard_init(void) {
    const ps2_status_t status = ps2_init();
    if (status == PS2_ABSENT) {
        return KEYBOARD_ABSENT;
    }
    pic_unmask(1);
    return status == PS2_OK ? KEYBOARD_OK : KEYBOARD_DEGRADED;
}

void keyboard_handle_irq(void) {
    uint8_t code;
    if (ps2_read_keyboard_byte(&code)) {
        process(code);
    }
}

bool keyboard_try_read(char* out) {
    if (head == tail) {
        return false;
    }
    *out = buffer[tail % BUFFER_SIZE];
    ++tail;
    return true;
}
