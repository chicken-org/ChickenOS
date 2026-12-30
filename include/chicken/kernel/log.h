/**
 * @file    include/chicken/kernel/log.h
 * @brief   Boot diagnostics to screen and COM1.
 * @usage   Used during initialisation.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_KERNEL_LOG_H
#define CHICKEN_KERNEL_LOG_H

#include <chicken/graphics/palette.h>
#include <stddef.h>

namespace chicken::kernel {

/** @brief Severity tag shown before a message. */
enum class LogLevel { Ok, Info, Warn, Fail };

/** @brief @param level Severity. @return Tag text, padded to a common width. */
const char* log_tag(LogLevel level);
/** @brief @param level Severity. @return Tag colour. */
graphics::Color log_color(LogLevel level);
/** @brief Recognise a tag at the start of a line. @param line Text. @param level Set on success. @return Tag length, or 0. */
size_t log_tag_match(const char* line, LogLevel& level);
/** @brief Write "[TAG] message". @param level Severity. @param message Text. */
void log(LogLevel level, const char* message);
/** @brief Log OK or FAIL from a result. @param success Result. @param message Text. @return success. */
bool log_result(bool success, const char* message);

} // namespace chicken::kernel

#endif /* CHICKEN_KERNEL_LOG_H */
