/**
 * @file    include/chicken/kernel/multiboot2.h
 * @brief   Multiboot2 boot information parser.
 * @usage   kernel_main parses the structure GRUB passes in.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#ifndef CHICKEN_KERNEL_MULTIBOOT2_H
#define CHICKEN_KERNEL_MULTIBOOT2_H

#include <chicken/graphics/framebuffer.h>
#include <stdint.h>

namespace chicken::kernel {

/** @brief Value GRUB leaves in EAX. */
constexpr uint32_t MULTIBOOT2_BOOT_MAGIC = 0x36D76289;

/** @brief What the kernel keeps from the boot information. */
struct BootInfo {
    graphics::FramebufferInfo framebuffer; /**< Valid if has_framebuffer. */
    bool has_framebuffer;                  /**< A framebuffer tag was present. */
    uint64_t info_end;                     /**< First byte after the boot data. */
};

/**
 * @brief Parse tags and fill the memory map.
 * @param magic   EAX at entry.
 * @param address EBX at entry.
 * @param out     Receives the result.
 * @return false if the magic, alignment or size is invalid.
 */
bool multiboot2_parse(uint32_t magic, uint64_t address, BootInfo& out);

} // namespace chicken::kernel

#endif /* CHICKEN_KERNEL_MULTIBOOT2_H */
