/**
 * @file    tests/test_main.cpp
 * @brief   Runs all host test groups.
 * @usage   Entry point of `make test`.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include "test.h"

int g_failures = 0;
int g_checks = 0;

int main() {
    test_string_and_memory();
    test_format_and_keymap();
    test_memory_management();
    test_kernel_logic();
    test_scrollback();
    test_scancode();
    test_shell_logic();
    test_text_logic();
    test_identity();
    test_diagnostics();
    test_tss();
    test_sanitizer();
    test_frame_allocator();
    test_page_table();
    test_kernel_map();
    test_page_fault();
    test_reclaim();
    test_heap();
    printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
