/**
 * @file    include/chicken/kernel/assert.h
 * @brief   Kernel assertion macro.
 * @usage   CHICKEN_ASSERT(expr) in C or C++ kernel code.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_KERNEL_ASSERT_H
#define CHICKEN_KERNEL_ASSERT_H

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Panic with the failed expression. @param expression Text. @param file Source file. @param line Line. */
__attribute__((noreturn)) void chicken_assert_fail(const char* expression,
                                                   const char* file, int line);

/** @brief Panic if expr is false. Always enabled. */
#define CHICKEN_ASSERT(expr) \
    ((expr) ? (void)0 : chicken_assert_fail(#expr, __FILE__, __LINE__))

#ifdef __cplusplus
}
#endif

#endif /* CHICKEN_KERNEL_ASSERT_H */
