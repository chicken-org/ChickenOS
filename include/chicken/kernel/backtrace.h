/**
 * @file    include/chicken/kernel/backtrace.h
 * @brief   Frame-pointer stack walking.
 * @usage   Used by Chicken Panic.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_KERNEL_BACKTRACE_H
#define CHICKEN_KERNEL_BACKTRACE_H

#include <stddef.h>
#include <stdint.h>

namespace chicken::kernel {

/** @brief Address ranges a walk is allowed to touch or report. */
struct BacktraceBounds {
    uint64_t stack_low, stack_high; /**< Readable stack, [low, high). */
    uint64_t text_low, text_high;   /**< Kernel code, [low, high). */
};

/**
 * @brief Collect return addresses without ever reading outside the stack.
 * @param frame_pointer Starting RBP.
 * @param bounds        Valid ranges.
 * @param out           Receives addresses.
 * @param max           Capacity of out.
 * @return Number of addresses stored.
 */
size_t backtrace_collect(uint64_t frame_pointer, const BacktraceBounds& bounds,
                         uint64_t* out, size_t max);

} // namespace chicken::kernel

#endif /* CHICKEN_KERNEL_BACKTRACE_H */
