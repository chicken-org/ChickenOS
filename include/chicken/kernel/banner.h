/**
 * @file    include/chicken/kernel/banner.h
 * @brief   Boot logo.
 * @usage   Printed once the console is ready.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#ifndef CHICKEN_KERNEL_BANNER_H
#define CHICKEN_KERNEL_BANNER_H

namespace chicken::kernel {

/** @brief Print the ASCII logo and version to screen and serial. */
void print_banner();

} // namespace chicken::kernel

#endif /* CHICKEN_KERNEL_BANNER_H */
