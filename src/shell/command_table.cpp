/**
 * @file    src/shell/command_table.cpp
 * @brief   Table mapping command names to handlers.
 * @usage   Read by the dispatcher and the help command.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/shell/command.h>

namespace chicken::shell {

namespace {

/* --- Internal Constants --- */

const Command COMMANDS[] = {
    {"info", Category::System, "info", "Show the system summary", command_info},
    {"memmap", Category::System, "memmap", "Show the physical memory map", command_memmap},
    {"pmm", Category::System, "pmm", "Show physical memory usage", command_pmm},
    {"dmesg", Category::System, "dmesg", "Show the kernel log", command_dmesg},
    {"uptime", Category::System, "uptime", "Show time since boot", command_uptime},
    {"date", Category::System, "date", "Show the date and time (UTC)", command_date},
    {"selftest", Category::System, "selftest", "Check hardware and kernel state", command_selftest},
    {"help", Category::Console, "help [command]", "List commands or describe one", command_help},
    {"clear", Category::Console, "clear", "Clear the screen", command_clear},
    {"history", Category::Console, "history", "List recent commands", command_history},
    {"echo", Category::Console, "echo <text>", "Print text", command_echo},
    {"colors", Category::Console, "colors", "Show the colour palette", command_colors},
    {"keytest", Category::Console, "keytest", "Show key events; Esc or Ctrl+C ends", command_keytest},
    {"cluck", Category::Fun, "cluck", "Summon a chicken", command_cluck},
    {"reboot", Category::Power, "reboot", "Restart the machine", command_reboot},
    {"halt", Category::Power, "halt", "Stop the CPU", command_halt},
    {"panic", Category::Power, "panic", "Trigger Chicken Panic (#DE)", command_panic},
};

} // namespace

/* --- Public API --- */

size_t command_count() { return sizeof(COMMANDS) / sizeof(COMMANDS[0]); }

const Command& command_at(size_t index) { return COMMANDS[index]; }

} // namespace chicken::shell
