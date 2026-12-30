/**
 * @file    src/kernel/log_tags.cpp
 * @brief   Names and colours of the log severity tags.
 * @usage   Shared by log() and dmesg; covered by host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/kernel/log.h>
#include <chicken/lib/string.h>

namespace chicken::kernel {

/* --- Public API --- */

const char* log_tag(LogLevel level) {
    switch (level) {
        case LogLevel::Ok: return "[OK]   ";
        case LogLevel::Warn: return "[WARN] ";
        case LogLevel::Fail: return "[FAIL] ";
        case LogLevel::Info: break;
    }
    return "[INFO] ";
}

graphics::Color log_color(LogLevel level) {
    switch (level) {
        case LogLevel::Ok: return graphics::Color::Success;
        case LogLevel::Warn: return graphics::Color::Accent;
        case LogLevel::Fail: return graphics::Color::Error;
        case LogLevel::Info: break;
    }
    return graphics::Color::Info;
}

size_t log_tag_match(const char* line, LogLevel& level) {
    const LogLevel levels[] = {LogLevel::Ok, LogLevel::Info, LogLevel::Warn,
                               LogLevel::Fail};
    for (const LogLevel candidate : levels) {
        const char* tag = log_tag(candidate);
        const size_t length = strlen(tag);
        if (strncmp(line, tag, length) == 0) {
            level = candidate;
            return length;
        }
    }
    return 0;
}

} // namespace chicken::kernel
