/**
 * @file    src/kernel/banner.cpp
 * @brief   ASCII ChickenOS logo.
 * @usage   Part of the boot sequence.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/drivers/serial.h>
#include <chicken/graphics/console.h>
#include <chicken/kernel/banner.h>
#include <chicken/kernel/version.h>
#include <chicken/lib/human.h>
#include <chicken/lib/string.h>
#include <chicken/memory/memory_map.h>
#include <chicken/memory/reclaim.h>

namespace chicken::kernel {

namespace {

/* --- Internal Constants --- */

const char* const LOGO =
    "   ___ _    _    _            ___  ___\n"
    "  / __| |_ (_)__| |_____ _ _ / _ \\/ __|\n"
    " | (__| ' \\| / _| / / -_) ' \\ (_) \\__ \\\n"
    "  \\___|_||_|_\\__|_\\_\\___|_||_\\___/|___/\n";

const char* const RULE = " >o)----------------------------------------\n";

/* --- Private Helpers --- */

void emit(const char* text, graphics::Color color) {
    serial_write(text);
    graphics::g_console.write_colored(text, color);
}

} // namespace

/* --- Public API --- */

void print_banner(const BootInfo& info) {
    using graphics::Color;
    char ram[HUMAN_BUFFER_SIZE];
    // Counts loader memory, which is reclaimed a few lines into boot, so this
    // matches what info reports afterwards.
    format_bytes_human(ram, sizeof(ram),
                       memory::memory_map_usable_bytes() +
                           memory::reclaimable_bytes(memory::memory_map_data(),
                                                     memory::memory_map_count()));

    emit(LOGO, Color::Accent);
    emit(RULE, Color::Accent);
    // ASCII separators: the font covers printable ASCII only.
    emit(" ChickenOS v" CHICKEN_VERSION " - " CHICKEN_ARCH " | ", Color::Text);
    emit(firmware_name(info.firmware), Color::Info);
    emit(" | ", Color::Text);
    emit(info.cpu.brand[0] != '\0' ? info.cpu.brand : info.cpu.vendor, Color::Info);
    emit(" | ", Color::Text);
    emit(ram, Color::Info);
    emit(" RAM\n\n", Color::Text);
}

} // namespace chicken::kernel
