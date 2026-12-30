/**
 * @file    include/chicken/drivers/pic.h
 * @brief   8259 Programmable Interrupt Controller pair.
 * @usage   Remapped at boot; the dispatcher acknowledges IRQs through it.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_DRIVERS_PIC_H
#define CHICKEN_DRIVERS_PIC_H

#include <chicken/lib/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Vector of IRQ0 after remapping (clear of CPU exceptions 0-31). */
#define PIC_MASTER_OFFSET 0x20
/** @brief Vector of IRQ8 after remapping. */
#define PIC_SLAVE_OFFSET 0x28

/** @brief Remap both PICs and mask every line. */
void pic_init(void);
/** @brief Enable one IRQ line. @param irq 0-15. */
void pic_unmask(uint8_t irq);
/** @brief Disable one IRQ line. @param irq 0-15. */
void pic_mask(uint8_t irq);
/** @brief Acknowledge an IRQ. @param irq 0-15. */
void pic_send_eoi(uint8_t irq);
/** @brief Detect and settle a spurious IRQ7 or IRQ15. @param irq 0-15. @return true if spurious. */
bool pic_handle_spurious(uint8_t irq);

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_DRIVERS_PIC_H */
