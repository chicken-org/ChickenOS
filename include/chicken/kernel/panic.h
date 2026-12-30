/**
 * @file    include/chicken/kernel/panic.h
 * @brief   Chicken Panic fatal error handler.
 * @usage   Called for CPU exceptions and unrecoverable kernel errors.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_KERNEL_PANIC_H
#define CHICKEN_KERNEL_PANIC_H

#include <chicken/arch/x86_64/interrupt_frame.h>

namespace chicken::kernel {

/** @brief Show the exception and registers, then halt. @param frame CPU state. */
[[noreturn]] void panic_exception(const arch::InterruptFrame& frame);
/** @brief Show a message, then halt. @param message Reason. */
[[noreturn]] void panic_message(const char* message);

} // namespace chicken::kernel

#endif /* CHICKEN_KERNEL_PANIC_H */
