/**
 * @file    include/chicken/shell/shell.h
 * @brief   Interactive shell entry point.
 * @usage   The last call made by kernel_main.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#ifndef CHICKEN_SHELL_SHELL_H
#define CHICKEN_SHELL_SHELL_H

namespace chicken::shell {

/** @brief Prompt, read and dispatch forever. */
[[noreturn]] void run();

} // namespace chicken::shell

#endif /* CHICKEN_SHELL_SHELL_H */
