/**
 * @file    src/shell/commands_log.cpp
 * @brief   dmesg.
 * @usage   Registered in command_table.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/graphics/console.h>
#include <chicken/kernel/log_buffer.h>
#include <chicken/shell/command.h>

namespace chicken::shell {

/* --- Public API --- */

void command_dmesg(const char*) {
    for (size_t i = 0; i < kernel::log_buffer_size(); ++i) {
        graphics::g_console.put_char(kernel::log_buffer_at(i));
    }
}

} // namespace chicken::shell
