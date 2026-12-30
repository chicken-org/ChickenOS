/**
 * @file    include/chicken/kernel/log.h
 * @brief   Boot diagnostics to screen and COM1.
 * @usage   Used during initialisation.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#ifndef CHICKEN_KERNEL_LOG_H
#define CHICKEN_KERNEL_LOG_H

namespace chicken::kernel {

/** @brief Severity tag shown before a message. */
enum class LogLevel { Ok, Info, Warn, Fail };

/** @brief Write "[TAG] message". @param level Severity. @param message Text. */
void log(LogLevel level, const char* message);
/** @brief Log OK or FAIL from a result. @param success Result. @param message Text. @return success. */
bool log_result(bool success, const char* message);

} // namespace chicken::kernel

#endif /* CHICKEN_KERNEL_LOG_H */
