/**
 * @file    src/drivers/keyboard.c
 * @brief   Connects the PS/2 port to the decoder and an event ring.
 * @usage   Single producer (IRQ1), single consumer (shell).
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/drivers/keyboard.h>
#include <chicken/drivers/pic.h>
#include <chicken/drivers/ps2.h>

/* --- Internal Constants --- */

#define QUEUE_SIZE 128 /* power of two: free-running indices stay valid */

static KeyEvent queue[QUEUE_SIZE];
static uint32_t head = 0; /* written only by the IRQ */
static uint32_t tail = 0; /* written only by the reader */
static ScancodeDecoder decoder;
static keyboard_status_t init_status = KEYBOARD_ABSENT;

/* --- Public API --- */

keyboard_status_t keyboard_status(void) { return init_status; }

static keyboard_status_t initialise(void) {
    scancode_reset(&decoder);
    const ps2_status_t status = ps2_init();
    if (status == PS2_ABSENT) {
        return KEYBOARD_ABSENT;
    }
    pic_unmask(1);
    return status == PS2_OK ? KEYBOARD_OK : KEYBOARD_DEGRADED;
}

keyboard_status_t keyboard_init(void) {
    init_status = initialise();
    return init_status;
}

void keyboard_handle_irq(void) {
    uint8_t code;
    KeyEvent event;
    if (!ps2_read_keyboard_byte(&code) || !scancode_decode(&decoder, code, &event)) {
        return;
    }
    const uint32_t at = head;
    if (at - __atomic_load_n(&tail, __ATOMIC_ACQUIRE) < QUEUE_SIZE) { /* else drop */
        queue[at % QUEUE_SIZE] = event;
        /* Release: the event is complete before the reader can see it. */
        __atomic_store_n(&head, at + 1, __ATOMIC_RELEASE);
    }
}

bool keyboard_try_read_event(KeyEvent* out) {
    const uint32_t at = tail;
    if (at == __atomic_load_n(&head, __ATOMIC_ACQUIRE)) {
        return false;
    }
    *out = queue[at % QUEUE_SIZE];
    __atomic_store_n(&tail, at + 1, __ATOMIC_RELEASE);
    return true;
}
