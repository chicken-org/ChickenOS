/**
 * @file    src/drivers/pit.c
 * @brief   PIT channel 0 as a periodic tick source.
 * @usage   Ticked from the interrupt dispatcher.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/drivers/pic.h>
#include <chicken/drivers/pit.h>
#include <chicken/drivers/port_io.h>

/* --- Internal Constants --- */

#define PIT_INPUT_HZ 1193182 /* fixed oscillator of the PC timer */
#define PIT_CHANNEL0 0x40
#define PIT_COMMAND 0x43
#define PIT_MODE_SQUARE_WAVE 0x36 /* channel 0, lobyte/hibyte, mode 3 */

/* Longest wait for a tick, in TSC cycles: over 200 ms on any CPU up to 5 GHz. */
#define PIT_CHECK_CYCLES (1ULL << 30)

static volatile uint64_t tick_count = 0;

/* --- Private Helpers --- */

static uint64_t read_tsc(void) {
    uint32_t low, high;
    __asm__ volatile("rdtsc" : "=a"(low), "=d"(high));
    return ((uint64_t)high << 32) | low;
}

/* --- Public API --- */

void pit_init(void) {
    const uint16_t divisor =
        (PIT_INPUT_HZ + PIT_FREQUENCY_HZ / 2) / PIT_FREQUENCY_HZ;
    outb(PIT_COMMAND, PIT_MODE_SQUARE_WAVE);
    outb(PIT_CHANNEL0, (uint8_t)(divisor & 0xFF));
    outb(PIT_CHANNEL0, (uint8_t)(divisor >> 8));
    pic_unmask(0);
}

void pit_handle_irq(void) { ++tick_count; }

uint64_t pit_ticks(void) { return tick_count; }

uint64_t pit_uptime_seconds(void) { return tick_count / PIT_FREQUENCY_HZ; }

bool pit_is_running(void) {
    const uint64_t start = pit_ticks();
    const uint64_t began = read_tsc();
    /* Spin rather than HLT: a dead timer would never wake the CPU. The limit is
     * in cycles, not loop passes: an emulated port write can be so fast that a
     * pass count ends before the next 10 ms tick. */
    while (pit_ticks() == start && read_tsc() - began < PIT_CHECK_CYCLES) {
        io_wait();
    }
    return pit_ticks() != start;
}
