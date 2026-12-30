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
#include <chicken/kernel/boot_info.h>
#include <chicken/kernel/version.h>
#include <chicken/memory/early_allocator.h>
#include <chicken/memory/hhdm.h>
#include <chicken/memory/memory_map.h>
#include <chicken/shell/command.h>

namespace chicken::shell {

using graphics::g_console;

extern "C" char __kernel_start[];

/* --- Public API --- */

void command_info(const char*) {
    const graphics::FramebufferInfo& fb = graphics::g_framebuffer.info();
    const kernel::BootInfo& boot = kernel::boot_info();
    g_console.write("OS          : ChickenOS v" CHICKEN_VERSION);
    g_console.write("\nArch        : " CHICKEN_ARCH);
    g_console.write("\nBootloader  : ");
    g_console.write(boot.bootloader_name);
    g_console.put_char(' ');
    g_console.write(boot.bootloader_version);
    g_console.write("\nHHDM offset : 0x");
    g_console.write_uint(memory::hhdm_offset(), 16, 16);
    g_console.write("\nKernel base : 0x");
    g_console.write_uint(reinterpret_cast<uint64_t>(__kernel_start), 16, 16);
    g_console.write("\nFramebuffer : 0x");
    g_console.write_uint(fb.address, 16, 16);
    g_console.write("\nResolution  : ");
    g_console.write_uint(fb.width);
    g_console.put_char('x');
    g_console.write_uint(fb.height);
    g_console.put_char('x');
    g_console.write_uint(fb.bpp);
    g_console.write("\nPitch       : ");
    g_console.write_uint(fb.pitch);
    g_console.write(" bytes\nUsable RAM  : ");
    g_console.write_uint(memory::memory_map_usable_bytes() >> 20);
    g_console.write(" MB\nEarly free  : ");
    g_console.write_uint(memory::early_allocator_free_bytes());
    g_console.write(" bytes\n");
}

void command_memmap(const char*) {
    g_console.write_colored("Base               Length             Type\n",
                            graphics::Color::Info);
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
