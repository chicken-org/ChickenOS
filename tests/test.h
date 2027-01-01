/**
 * @file    tests/test.h
 * @brief   Minimal host test harness.
 * @usage   Included by every file in tests/.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_TESTS_TEST_H
#define CHICKEN_TESTS_TEST_H

#include <stdio.h>

/** @brief Failed checks so far. */
extern int g_failures;
/** @brief Checks executed so far. */
extern int g_checks;

/** @brief Record a failure, with location, if expr is false. */
#define CHECK(expr)                                                  \
    do {                                                             \
        ++g_checks;                                                  \
        if (!(expr)) {                                               \
            ++g_failures;                                            \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr);   \
        }                                                            \
    } while (0)

/** @brief string.h and memory functions. */
void test_string_and_memory();
/** @brief format_uint and keymap. */
void test_format_and_keymap();
/** @brief Memory map and early allocator. */
void test_memory_management();
/** @brief Framebuffer validation, log ring and backtrace. */
void test_kernel_logic();

/** @brief Scrollback ring and view. */
void test_scrollback();
/** @brief Scancode decoder. */
void test_scancode();
/** @brief Line buffer, history and completion. */
void test_shell_logic();
/** @brief Bounded strings, formatting, dates, word jumps and font. */
void test_text_logic();
/** @brief CPUID, dates, log tags and memory totals. */
void test_identity();
/** @brief Font orientation, CPU flags, Esc, line kills, scrollbar and RTC. */
void test_diagnostics();
/** @brief TSS layout, descriptor encoding and stack lookup. */
void test_tss();
/** @brief Memory map sanitizer. */
void test_sanitizer();
/** @brief Frame allocator, PMM wrapper and the early pool. */
void test_frame_allocator();
/** @brief 4-level page-table helpers. */
void test_page_table();
/** @brief Kernel address space plan and its tables. */
void test_kernel_map();
/** @brief Reclaiming bootloader memory. */
void test_reclaim();
/** @brief Kernel heap and its window. */
void test_heap();
/** @brief Page fault error code text. */
void test_page_fault();

#endif /* CHICKEN_TESTS_TEST_H */
