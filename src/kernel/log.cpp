/**
 * @file    src/kernel/log.cpp
 * @brief   Boot logger: screen, COM1 and the dmesg buffer.
 * @usage   Screen output is skipped until the console is initialised.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/drivers/serial.h>
#include <chicken/graphics/console.h>
#include <chicken/kernel/log.h>
#include <chicken/kernel/log_buffer.h>

namespace chicken::kernel {

/* --- Public API --- */

void log(LogLevel level, const char* message) {
    using namespace graphics;
    const char* tag = "[INFO] ";
    uint32_t color = theme::INFO;
    if (level == LogLevel::Ok) {
        tag = "[OK]   ";
        color = theme::SUCCESS;
    } else if (level == LogLevel::Warn) {
        tag = "[WARN] ";
        color = theme::ACCENT;
    } else if (level == LogLevel::Fail) {
        tag = "[FAIL] ";
        color = theme::ERROR;
    }

    log_buffer_append(tag);
    log_buffer_append(message);
    log_buffer_append("\n");

    serial_write(tag);
    serial_write(message);
    serial_write("\n");

    g_console.write_colored(tag, color);
    g_console.write(message);
    g_console.put_char('\n');
}

bool log_result(bool success, const char* message) {
    log(success ? LogLevel::Ok : LogLevel::Fail, message);
    return success;
}

} // namespace chicken::kernel
