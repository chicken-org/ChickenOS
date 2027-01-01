/**
 * @file    include/chicken/kernel/version.h
 * @brief   Version and architecture strings.
 * @usage   Used by the banner, status bar and info command.
 *
 * Copyright (c) 2026 Muhammad Nouraei.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_KERNEL_VERSION_H
#define CHICKEN_KERNEL_VERSION_H

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Release number. */
#define CHICKEN_VERSION "0.2.7.2"
/** @brief Target architecture. */
#define CHICKEN_ARCH "x86_64"

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_KERNEL_VERSION_H */
