/**
 * @file    include/chicken/drivers/keyboard.h
 * @brief   PS/2 keyboard input.
 * @usage   IRQ1 fills a ring buffer that the shell drains.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#ifndef CHICKEN_DRIVERS_KEYBOARD_H
#define CHICKEN_DRIVERS_KEYBOARD_H

#include <chicken/lib/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Drain stale data and unmask IRQ1. @return false if no controller responds. */
bool keyboard_init(void);
/** @brief IRQ1 handler: read one scancode. */
void keyboard_handle_irq(void);
/** @brief Take one buffered character. @param out Destination. @return false if empty. */
bool keyboard_try_read(char* out);

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_DRIVERS_KEYBOARD_H */
