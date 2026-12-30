/**
 * @file    src/shell/commands_memory.cpp
 * @brief   pmm: physical frame and early pool usage.
 * @usage   Registered in command_table.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/graphics/console.h>
#include <chicken/lib/human.h>
#include <chicken/lib/string.h>
#include <chicken/memory/early_allocator.h>
#include <chicken/memory/pmm.h>
#include <chicken/shell/command.h>

namespace chicken::shell {

using graphics::g_console;

namespace {

/* --- Internal Constants --- */

constexpr size_t LABEL_WIDTH = 14;

/* --- Private Helpers --- */

void label(const char* name) {
    g_console.write("  ");
    g_console.write_colored(name, graphics::Color::Info);
    for (size_t used = strlen(name); used < LABEL_WIDTH; ++used) {
        g_console.put_char(' ');
    }
}

void write_bytes(uint64_t bytes) {
    char text[HUMAN_BUFFER_SIZE];
    format_bytes_human(text, sizeof(text), bytes);
    g_console.write(text);
}

void frame_row(const char* name, uint64_t frames) {
    label(name);
    write_bytes(frames * memory::FRAME_SIZE);
    g_console.write(" (");
    g_console.write_uint(frames);
    g_console.write(" frames)\n");
}

} // namespace

/* --- Public API --- */

void command_pmm(const char*) {
    if (!memory::pmm_ready()) {
        g_console.write_colored("pmm: not initialised.\n", graphics::Color::Error);
        return;
    }
    const memory::FrameStats stats = memory::pmm_stats();
    g_console.write_colored("Physical memory manager\n", graphics::Color::Accent);
    frame_row("Tracked", stats.total_frames);
    label("Range");
    g_console.write("0x0000000000000000 - 0x");
    g_console.write_uint(stats.total_frames * memory::FRAME_SIZE - 1, 16, 16);
    g_console.put_char('\n');
    frame_row("Free", stats.free_frames);
    frame_row("Used", stats.used_frames);
    label("Bitmap");
    g_console.write("0x");
    g_console.write_uint(stats.bitmap_phys, 16, 16);
    g_console.write(", ");
    g_console.write_uint(stats.bitmap_bytes);
    g_console.write(" bytes\n");
    label("Early pool");
    write_bytes(memory::early_allocator_free_bytes());
    g_console.write(" free of ");
    write_bytes(memory::early_allocator_total_bytes());
    g_console.put_char('\n');
}

} // namespace chicken::shell
