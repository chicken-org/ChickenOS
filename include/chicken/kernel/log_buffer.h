/**
 * @file    include/chicken/kernel/log_buffer.h
 * @brief   Fixed-size circular store of kernel log text.
 * @usage   Written by log(); printed by the dmesg command.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_KERNEL_LOG_BUFFER_H
#define CHICKEN_KERNEL_LOG_BUFFER_H

#include <stddef.h>

namespace chicken::kernel {

/** @brief Bytes retained; older text is overwritten. */
constexpr size_t LOG_BUFFER_CAPACITY = 8192;

/** @brief Forget everything. */
void log_buffer_reset();
/** @brief Append text. @param text NUL-terminated string. */
void log_buffer_append(const char* text);
/** @brief @return Bytes currently held. */
size_t log_buffer_size();
/** @brief Read a byte. @param index 0 is the oldest. @return Byte, or NUL if out of range. */
char log_buffer_at(size_t index);

} // namespace chicken::kernel

#endif /* CHICKEN_KERNEL_LOG_BUFFER_H */
