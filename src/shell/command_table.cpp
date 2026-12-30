/**
 * @file    src/shell/command_table.cpp
 * @brief   Table mapping command names to handlers.
 * @usage   Read by the dispatcher and the help command.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/shell/command.h>

namespace chicken::shell {

namespace {

/* --- Internal Constants --- */

const Command COMMANDS[] = {
    {"help", "List all commands", command_help},
    {"clear", "Clear the screen", command_clear},
    {"cluck", "Summon a chicken", command_cluck},
    {"info", "Show system information", command_info},
    {"memmap", "Show the physical memory map", command_memmap},
    {"dmesg", "Show the kernel log", command_dmesg},
    {"history", "List recent commands", command_history},
    {"uptime", "Show time since boot", command_uptime},
    {"echo", "Print text: echo <text>", command_echo},
    {"colors", "Show the colour palette", command_colors},
    {"panic", "Trigger Chicken Panic (#DE)", command_panic},
    {"reboot", "Restart the machine", command_reboot},
    {"halt", "Stop the CPU", command_halt},
};

} // namespace

/* --- Public API --- */

size_t command_count() { return sizeof(COMMANDS) / sizeof(COMMANDS[0]); }

const Command& command_at(size_t index) { return COMMANDS[index]; }

} // namespace chicken::shell
