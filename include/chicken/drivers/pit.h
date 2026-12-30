/**
 * @file    include/chicken/drivers/pit.h
 * @brief   8253/8254 system timer.
 * @usage   Provides ticks for uptime and the cluck command.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_DRIVERS_PIT_H
#define CHICKEN_DRIVERS_PIT_H

#include <chicken/lib/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Timer interrupt rate. */
#define PIT_FREQUENCY_HZ 100

/** @brief Program channel 0 and unmask IRQ0. */
void pit_init(void);
/** @brief IRQ0 handler: count one tick. */
void pit_handle_irq(void);
/** @brief Wait, bounded, for the next tick. Interrupts must be on. @return false if none came. */
bool pit_is_running(void);
/** @brief Ticks since pit_init(). @return Tick count. */
uint64_t pit_ticks(void);
/** @brief Whole seconds since pit_init(). @return Seconds. */
uint64_t pit_uptime_seconds(void);

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_DRIVERS_PIT_H */
