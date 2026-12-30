/**
 * @file    include/chicken/kernel/banner.h
 * @brief   Boot logo.
 * @usage   Printed once the console is ready.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_KERNEL_BANNER_H
#define CHICKEN_KERNEL_BANNER_H

#include <chicken/kernel/boot_info.h>

namespace chicken::kernel {

/** @brief Print the logo and a machine summary line to screen and serial. @param info Boot facts. */
void print_banner(const BootInfo& info);

} // namespace chicken::kernel

#endif /* CHICKEN_KERNEL_BANNER_H */
