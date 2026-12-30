/**
 * @file    src/drivers/ps2.c
 * @brief   8042 initialisation with bounded waits.
 * @usage   Runs with interrupts disabled, before IRQ1 is unmasked.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/drivers/port_io.h>
#include <chicken/drivers/ps2.h>

/* --- Internal Constants --- */

#define DATA_PORT 0x60
#define COMMAND_PORT 0x64 /* status on read */
#define STATUS_OUTPUT_FULL 0x01
#define STATUS_INPUT_FULL 0x02
#define STATUS_FROM_PORT2 0x20

#define CMD_READ_CONFIG 0x20
#define CMD_WRITE_CONFIG 0x60
#define CMD_DISABLE_PORT2 0xA7
#define CMD_SELF_TEST 0xAA
#define CMD_DISABLE_PORT1 0xAD
#define CMD_ENABLE_PORT1 0xAE
#define CMD_PULSE_RESET 0xFE
#define SELF_TEST_PASSED 0x55

#define CONFIG_IRQ1 0x01
#define CONFIG_IRQ12 0x02
#define CONFIG_PORT1_CLOCK_OFF 0x10
#define CONFIG_TRANSLATE 0x40 /* controller converts set 2 to set 1 */

#define KEYBOARD_ENABLE_SCANNING 0xF4
#define KEYBOARD_ACK 0xFA
#define SPIN_LIMIT 100000

/* --- Private Helpers --- */

static bool wait_can_write(void) {
    for (int i = 0; i < SPIN_LIMIT; ++i) {
        if (!(inb(COMMAND_PORT) & STATUS_INPUT_FULL)) {
            return true;
        }
        io_wait();
    }
    return false;
}

static bool write_port(uint16_t port, uint8_t value) {
    if (!wait_can_write()) {
        return false;
    }
    outb(port, value);
    return true;
}

static bool read_data(uint8_t* out) {
    for (int i = 0; i < SPIN_LIMIT; ++i) {
        if (inb(COMMAND_PORT) & STATUS_OUTPUT_FULL) {
            *out = inb(DATA_PORT);
            return true;
        }
        io_wait();
    }
    return false;
}

static void flush_output(void) {
    for (int i = 0; i < 64 && (inb(COMMAND_PORT) & STATUS_OUTPUT_FULL); ++i) {
        (void)inb(DATA_PORT);
        io_wait();
    }
}

static bool write_config(uint8_t config) {
    return write_port(COMMAND_PORT, CMD_WRITE_CONFIG) && write_port(DATA_PORT, config);
}

/* --- Public API --- */

ps2_status_t ps2_init(void) {
    if (inb(COMMAND_PORT) == 0xFF) {
        return PS2_ABSENT; /* floating bus */
    }
    bool clean = write_port(COMMAND_PORT, CMD_DISABLE_PORT1);
    clean &= write_port(COMMAND_PORT, CMD_DISABLE_PORT2);
    flush_output();

    uint8_t config = 0;
    const bool have_config =
        write_port(COMMAND_PORT, CMD_READ_CONFIG) && read_data(&config);
    clean &= have_config;
    if (have_config) {
        /* No IRQs while we poll for replies. */
        clean &= write_config((uint8_t)(config & ~(CONFIG_IRQ1 | CONFIG_IRQ12)));
    }

    uint8_t reply = 0;
    clean &= write_port(COMMAND_PORT, CMD_SELF_TEST) && read_data(&reply) &&
             reply == SELF_TEST_PASSED;

    /* Written after the self-test, which resets some controllers. */
    if (have_config) {
        config |= CONFIG_IRQ1 | CONFIG_TRANSLATE;
        config &= (uint8_t)~(CONFIG_IRQ12 | CONFIG_PORT1_CLOCK_OFF);
    }
    clean &= write_port(COMMAND_PORT, CMD_ENABLE_PORT1);

    /* IRQ1 stays off in the config until the device has answered. */
    if (have_config) {
        clean &= write_config((uint8_t)(config & ~CONFIG_IRQ1));
    }
    flush_output(); /* a key pressed during boot must not pose as the ACK */
    clean &= write_port(DATA_PORT, KEYBOARD_ENABLE_SCANNING) && read_data(&reply) &&
             reply == KEYBOARD_ACK;
    if (have_config) {
        clean &= write_config(config);
    }
    flush_output();
    return clean ? PS2_OK : PS2_DEGRADED;
}

bool ps2_read_keyboard_byte(uint8_t* out) {
    const uint8_t status = inb(COMMAND_PORT);
    if (!(status & STATUS_OUTPUT_FULL)) {
        return false;
    }
    const uint8_t value = inb(DATA_PORT); /* always consume */
    if (status & STATUS_FROM_PORT2) {
        return false;
    }
    *out = value;
    return true;
}

void ps2_pulse_reset(void) {
    if (inb(COMMAND_PORT) == 0xFF) {
        return; /* floating bus: there is no controller to wait for */
    }
    (void)wait_can_write(); /* try the pulse even if the controller seems busy */
    outb(COMMAND_PORT, CMD_PULSE_RESET);
    for (int i = 0; i < SPIN_LIMIT; ++i) {
        io_wait(); /* give the reset time to land */
    }
}
