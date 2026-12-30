/**
 * @file    src/kernel/backtrace.cpp
 * @brief   Defensive RBP chain walker.
 * @usage   Pure logic, also exercised by host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/kernel/backtrace.h>

namespace chicken::kernel {

/* --- Public API --- */

size_t backtrace_collect(uint64_t frame_pointer, const BacktraceBounds& bounds,
                         uint64_t* out, size_t max) {
    constexpr uint64_t FRAME_SIZE = 16; // saved RBP + return address
    size_t count = 0;
    while (count < max) {
        if ((frame_pointer & 7) != 0 || frame_pointer < bounds.stack_low ||
            frame_pointer >= bounds.stack_high ||
            bounds.stack_high - frame_pointer < FRAME_SIZE) {
            break;
        }
        const auto* frame = reinterpret_cast<const uint64_t*>(frame_pointer);
        const uint64_t next = frame[0];
        const uint64_t return_address = frame[1];
        if (return_address < bounds.text_low || return_address >= bounds.text_high) {
            break;
        }
        out[count++] = return_address;
        if (next <= frame_pointer) {
            break; // stacks grow down, so callers are higher; stops cycles
        }
        frame_pointer = next;
    }
    return count;
}

} // namespace chicken::kernel
