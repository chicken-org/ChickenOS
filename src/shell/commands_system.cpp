/**
 * @file    src/shell/commands_system.cpp
 * @brief   info, memmap and uptime.
 * @usage   Registered in command_table.cpp.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/drivers/pit.h>
#include <chicken/graphics/console.h>
#include <chicken/graphics/framebuffer.h>
#include <chicken/kernel/version.h>
#include <chicken/memory/memory_map.h>
#include <chicken/shell/command.h>

namespace chicken::shell {

using graphics::g_console;

/* --- Public API --- */

void command_info(const char*) {
    const graphics::FramebufferInfo& fb = graphics::g_framebuffer.info();
    g_console.write("OS          : ChickenOS v" CHICKEN_VERSION);
    g_console.write("\nArch        : " CHICKEN_ARCH);
    g_console.write("\nResolution  : ");
    g_console.write_uint(fb.width);
    g_console.put_char('x');
    g_console.write_uint(fb.height);
    g_console.put_char('x');
    g_console.write_uint(fb.bpp);
    g_console.write("\nPitch       : ");
    g_console.write_uint(fb.pitch);
    g_console.write(" bytes\nFramebuffer : 0x");
    g_console.write_uint(fb.address, 16, 8);
    g_console.write("\nUsable RAM  : ");
    g_console.write_uint(memory::memory_map_usable_bytes() >> 20);
    g_console.write(" MB\n");
}

void command_memmap(const char*) {
    g_console.write_colored("Base               Length             Type\n",
                            graphics::theme::INFO);
    for (size_t i = 0; i < memory::memory_map_count(); ++i) {
        const memory::Region& region = memory::memory_map_region(i);
        g_console.write("0x");
        g_console.write_uint(region.base, 16, 16);
        g_console.write(" 0x");
        g_console.write_uint(region.length, 16, 16);
        g_console.put_char(' ');
        g_console.write(memory::memory_map_type_name(region.type));
        g_console.put_char('\n');
    }
}

void command_uptime(const char*) {
    const uint64_t ticks = pit_ticks();
    const uint64_t seconds = ticks / PIT_FREQUENCY_HZ;
    g_console.write("Uptime ");
    g_console.write_uint(seconds / 3600, 10, 2);
    g_console.put_char(':');
    g_console.write_uint((seconds / 60) % 60, 10, 2);
    g_console.put_char(':');
    g_console.write_uint(seconds % 60, 10, 2);
    g_console.write(" (");
    g_console.write_uint(ticks);
    g_console.write(" ticks)\n");
}

} // namespace chicken::shell
