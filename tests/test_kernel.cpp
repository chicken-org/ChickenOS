/**
 * @file    tests/test_kernel.cpp
 * @brief   Tests for framebuffer validation, log ring and backtrace.
 * @usage   Part of `make test`.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/graphics/framebuffer.h>
#include <chicken/kernel/backtrace.h>
#include <chicken/kernel/log_buffer.h>

#include "test.h"

using namespace chicken;

namespace {

void test_framebuffer_validation() {
    const graphics::FramebufferInfo good{0xFFFF8000FD000000, 4096, 1024, 768, 32, 1,
                                         8, 16, 8, 8, 8, 0};
    CHECK(graphics::framebuffer_is_valid(good));
    auto bad = [&](auto change) {
        graphics::FramebufferInfo info = good;
        change(info);
        CHECK(!graphics::framebuffer_is_valid(info));
    };
    bad([](auto& i) { i.address = 0; });
    bad([](auto& i) { i.address = UINT64_MAX - 3; });
    bad([](auto& i) { i.bpp = 24; });
    bad([](auto& i) { i.pitch = 4092; });
    bad([](auto& i) { i.pitch = 4098; });
    bad([](auto& i) { i.pitch = UINT64_MAX - 3; });
    bad([](auto& i) { i.width = 0; });
    bad([](auto& i) { i.height = 1u << 20; });
    bad([](auto& i) { i.memory_model = 0; });
    bad([](auto& i) { i.green_size = 6; });
    bad([](auto& i) { i.red_shift = 25; });
}

void test_log_ring() {
    kernel::log_buffer_reset();
    CHECK(kernel::log_buffer_size() == 0 && kernel::log_buffer_at(0) == '\0');
    kernel::log_buffer_append("hi");
    CHECK(kernel::log_buffer_size() == 2 && kernel::log_buffer_at(1) == 'i');
    for (size_t i = 0; i < kernel::LOG_BUFFER_CAPACITY; ++i) {
        kernel::log_buffer_append("x");
    }
    kernel::log_buffer_append("end");
    CHECK(kernel::log_buffer_size() == kernel::LOG_BUFFER_CAPACITY);
    CHECK(kernel::log_buffer_at(0) == 'x');
    CHECK(kernel::log_buffer_at(kernel::LOG_BUFFER_CAPACITY - 1) == 'd');
}

void test_backtrace() {
    uint64_t stack[8] = {};
    const auto address = [&](int i) { return reinterpret_cast<uint64_t>(&stack[i]); };
    const kernel::BacktraceBounds bounds{address(0), address(0) + sizeof(stack), 100, 200};
    stack[0] = address(2);
    stack[1] = 110;
    stack[2] = address(4);
    stack[3] = 120;
    stack[4] = 0;
    stack[5] = 130;
    uint64_t out[8];
    CHECK(kernel::backtrace_collect(address(0), bounds, out, 8) == 3);
    CHECK(out[0] == 110 && out[2] == 130);
    CHECK(kernel::backtrace_collect(address(0), bounds, out, 2) == 2);
    CHECK(kernel::backtrace_collect(0, bounds, out, 8) == 0);
    CHECK(kernel::backtrace_collect(address(0) + 1, bounds, out, 8) == 0);
    CHECK(kernel::backtrace_collect(address(7), bounds, out, 8) == 0); // no room
    CHECK(kernel::backtrace_collect(UINT64_MAX - 7, bounds, out, 8) == 0);
    stack[2] = address(0); // cycle
    CHECK(kernel::backtrace_collect(address(0), bounds, out, 8) == 2);
    stack[1] = 999; // not kernel text
    CHECK(kernel::backtrace_collect(address(0), bounds, out, 8) == 0);
}

} // namespace

void test_kernel_logic() {
    test_framebuffer_validation();
    test_log_ring();
    test_backtrace();
}
