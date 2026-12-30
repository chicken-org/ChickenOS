/**
 * @file    src/kernel/log_buffer.cpp
 * @brief   Ring buffer behind dmesg.
 * @usage   Single CPU; appended only from normal kernel context.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/kernel/log_buffer.h>

namespace chicken::kernel {

namespace {

/* --- Internal Constants --- */

char ring[LOG_BUFFER_CAPACITY];
size_t oldest = 0;
size_t used = 0;

} // namespace

/* --- Public API --- */

void log_buffer_reset() {
    oldest = 0;
    used = 0;
}

void log_buffer_append(const char* text) {
    for (; *text != '\0'; ++text) {
        ring[(oldest + used) % LOG_BUFFER_CAPACITY] = *text;
        if (used < LOG_BUFFER_CAPACITY) {
            ++used;
        } else {
            oldest = (oldest + 1) % LOG_BUFFER_CAPACITY;
        }
    }
}

size_t log_buffer_size() { return used; }

char log_buffer_at(size_t index) {
    return index < used ? ring[(oldest + index) % LOG_BUFFER_CAPACITY] : '\0';
}

} // namespace chicken::kernel
