/**
 * @file    include/chicken/drivers/port_io.h
 * @brief   x86 port input and output.
 * @usage   Used by every legacy hardware driver.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_DRIVERS_PORT_IO_H
#define CHICKEN_DRIVERS_PORT_IO_H

#include <chicken/lib/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Write a byte. @param port I/O port. @param value Data. */
static inline void outb(uint16_t port, uint8_t value) {
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

/** @brief Read a byte. @param port I/O port. @return Data. */
static inline uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

/** @brief Write a word. @param port I/O port. @param value Data. */
static inline void outw(uint16_t port, uint16_t value) {
    __asm__ volatile("outw %0, %1" : : "a"(value), "Nd"(port));
}

/** @brief Read a word. @param port I/O port. @return Data. */
static inline uint16_t inw(uint16_t port) {
    uint16_t value;
    __asm__ volatile("inw %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

/** @brief Short delay for slow chips, via the unused POST code port 0x80. */
static inline void io_wait(void) { outb(0x80, 0); }

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_DRIVERS_PORT_IO_H */
