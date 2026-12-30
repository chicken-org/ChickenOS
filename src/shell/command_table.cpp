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
    {"info", Category::System, "Show the system summary", command_info},
    {"memmap", Category::System, "Show the physical memory map", command_memmap},
    {"dmesg", Category::System, "Show the kernel log", command_dmesg},
    {"uptime", Category::System, "Show time since boot", command_uptime},
    {"date", Category::System, "Show the date and time (UTC)", command_date},
    {"help", Category::Console, "List all commands", command_help},
    {"clear", Category::Console, "Clear the screen", command_clear},
    {"history", Category::Console, "List recent commands", command_history},
    {"echo", Category::Console, "Print text: echo <text>", command_echo},
    {"colors", Category::Console, "Show the colour palette", command_colors},
    {"cluck", Category::Fun, "Summon a chicken", command_cluck},
    {"reboot", Category::Power, "Restart the machine", command_reboot},
    {"halt", Category::Power, "Stop the CPU", command_halt},
    {"panic", Category::Power, "Trigger Chicken Panic (#DE)", command_panic},
};

} // namespace

/* --- Public API --- */

size_t command_count() { return sizeof(COMMANDS) / sizeof(COMMANDS[0]); }

const Command& command_at(size_t index) { return COMMANDS[index]; }

} // namespace chicken::shell
