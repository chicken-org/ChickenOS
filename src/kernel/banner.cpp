/**
 * @file    src/kernel/banner.cpp
 * @brief   ASCII ChickenOS logo.
 * @usage   Part of the boot sequence.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/drivers/serial.h>
#include <chicken/graphics/console.h>
#include <chicken/kernel/banner.h>
#include <chicken/kernel/version.h>

namespace chicken::kernel {

namespace {

/* --- Internal Constants --- */

const char* const LOGO =
    "   ____ _     _      _               ___  ____\n"
    "  / ___| |__ (_) ___| | _____ _ __  / _ \\/ ___|\n"
    " | |   | '_ \\| |/ __| |/ / _ \\ '_ \\| | | \\___ \\\n"
    " | |___| | | | | (__|   <  __/ | | | |_| |___) |\n"
    "  \\____|_| |_|_|\\___|_|\\_\\___|_| |_|\\___/|____/\n";

const char* const VERSION_LINE =
    "  ChickenOS v" CHICKEN_VERSION " (" CHICKEN_ARCH ")\n\n";

} // namespace

/* --- Public API --- */

void print_banner() {
    serial_write(LOGO);
    serial_write(VERSION_LINE);
    graphics::g_console.write_colored(LOGO, graphics::theme::ACCENT);
    graphics::g_console.write_colored(VERSION_LINE, graphics::theme::INFO);
}

} // namespace chicken::kernel
