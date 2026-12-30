/**
 * @file    src/drivers/serial.c
 * @brief   16550 UART driver for COM1.
 * @usage   Polled output only; safe to call with interrupts disabled.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/drivers/port_io.h>
#include <chicken/drivers/serial.h>

/* --- Internal Constants --- */

#define COM1 0x3F8
#define LINE_STATUS_TX_EMPTY 0x20
#define LINE_STATUS_DATA_READY 0x01
#define TX_SPIN_LIMIT 100000

static bool serial_ready = false;

/* --- Private Helpers --- */

static void transmit(uint8_t byte) {
    /* Bounded wait: broken hardware must not hang the kernel. */
    for (int i = 0; i < TX_SPIN_LIMIT; ++i) {
        if (inb(COM1 + 5) & LINE_STATUS_TX_EMPTY) {
            break;
        }
    }
    outb(COM1, byte);
}

/* Discard stale receive data; bounded in case the port floats. */
static void drain_receiver(void) {
    for (int i = 0; i < 256 && (inb(COM1 + 5) & LINE_STATUS_DATA_READY); ++i) {
        (void)inb(COM1);
    }
}

/* --- Public API --- */

bool serial_init(void) {
    outb(COM1 + 1, 0x00); /* no UART interrupts */
    outb(COM1 + 3, 0x80); /* DLAB=1 exposes the baud divisor */
    outb(COM1 + 0, 0x03); /* divisor 3 = 38400 baud (low byte) */
    outb(COM1 + 1, 0x00); /* divisor high byte */
    outb(COM1 + 3, 0x03); /* 8 data bits, no parity, 1 stop; DLAB=0 */
    outb(COM1 + 2, 0xC7); /* enable and clear FIFOs, 14-byte threshold */
    drain_receiver();
    outb(COM1 + 4, 0x1E); /* loopback mode for self-test */
    drain_receiver();
    transmit(0xAE); /* waits (bounded) for TX-empty first */

    /* Loopback data can take a moment to arrive on real hardware. */
    for (int i = 0; i < TX_SPIN_LIMIT && !(inb(COM1 + 5) & LINE_STATUS_DATA_READY); ++i) {
    }
    serial_ready = (inb(COM1) == 0xAE);
    outb(COM1 + 4, 0x0F); /* normal mode: DTR, RTS, OUT1, OUT2 */
    drain_receiver();     /* nothing from the self-test stays behind */
    return serial_ready;
}

bool serial_is_ready(void) { return serial_ready; }

void serial_write_char(char c) {
    if (!serial_ready) {
        return;
    }
    if (c == '\n') {
        transmit('\r');
    }
    transmit((uint8_t)c);
}

void serial_write(const char* text) {
    while (*text != '\0') {
        serial_write_char(*text++);
    }
}
