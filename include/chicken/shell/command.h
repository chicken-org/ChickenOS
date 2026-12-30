/**
 * @file    include/chicken/shell/command.h
 * @brief   Command registry and handler declarations.
 * @usage   Add a command by declaring it here and listing it in command_table.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_SHELL_COMMAND_H
#define CHICKEN_SHELL_COMMAND_H

#include <stddef.h>

namespace chicken::shell {

/** @brief Heading a command is listed under by help. */
enum class Category { System, Console, Fun, Power };

/** @brief One dispatch table entry. */
struct Command {
    const char* name;                 /**< Word typed by the user. */
    Category category;                /**< help heading. */
    const char* usage;                /**< Invocation syntax. */
    const char* help;                 /**< One-line description. */
    void (*handler)(const char* args); /**< Receives text after the name. */
};

/** @brief @return Number of commands. */
size_t command_count();
/** @brief Get an entry. @param index Below command_count(). @return Command. */
const Command& command_at(size_t index);

/** @brief List commands, or describe one. @param args Empty or a command name. */
void command_help(const char* args);
/** @brief Echo key events until Esc or Ctrl+C. @param args Unused. */
void command_keytest(const char* args);
/** @brief Check hardware and kernel state. @param args Unused. */
void command_selftest(const char* args);
/** @brief Clear the screen. @param args Unused. */
void command_clear(const char* args);
/** @brief Print the arguments. @param args Text. */
void command_echo(const char* args);
/** @brief Show palette swatches. @param args Unused. */
void command_colors(const char* args);
/** @brief Print a chicken and a quote. @param args Unused. */
void command_cluck(const char* args);
/** @brief Show system information. @param args Unused. */
void command_info(const char* args);
/** @brief Show memory regions. @param args Unused. */
void command_memmap(const char* args);
/** @brief Show physical frame usage. @param args Unused. */
void command_pmm(const char* args);
/** @brief Show time since boot. @param args Unused. */
void command_uptime(const char* args);
/** @brief Show the current UTC date and time. @param args Unused. */
void command_date(const char* args);
/** @brief Print the kernel log buffer. @param args Unused. */
void command_dmesg(const char* args);
/** @brief List recent commands. @param args Unused. */
void command_history(const char* args);
/** @brief Trigger a divide error. @param args Unused. */
void command_panic(const char* args);
/** @brief Reset the machine. @param args Unused. */
void command_reboot(const char* args);
/** @brief Halt the CPU. @param args Unused. */
void command_halt(const char* args);

} // namespace chicken::shell

#endif /* CHICKEN_SHELL_COMMAND_H */
