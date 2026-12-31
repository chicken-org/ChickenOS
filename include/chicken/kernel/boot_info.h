/**
 * @file    include/chicken/kernel/boot_info.h
 * @brief   Bootloader-independent description of the machine at entry.
 * @usage   Filled by the boot adapter; consumed by kernel_main and info.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_KERNEL_BOOT_INFO_H
#define CHICKEN_KERNEL_BOOT_INFO_H

#include <chicken/arch/x86_64/cpuid.h>
#include <chicken/graphics/framebuffer.h>
#include <stdint.h>

namespace chicken::kernel {

/** @brief Capacity of the copied loader strings, including the NUL. */
constexpr unsigned BOOT_STRING_CAPACITY = 64;

/** @brief Firmware that started the loader. */
enum class Firmware { Unknown, Bios, Uefi32, Uefi64 };

/** @brief @param firmware Kind. @return Display name. */
constexpr const char* firmware_name(Firmware firmware) {
    switch (firmware) {
        case Firmware::Bios: return "BIOS";
        case Firmware::Uefi32: return "UEFI (32-bit)";
        case Firmware::Uefi64: return "UEFI (64-bit)";
        case Firmware::Unknown: break;
    }
    return "Unknown";
}

/** @brief What the kernel learns about the machine at entry. */
struct BootInfo {
    uint64_t hhdm_offset;                  /**< Virtual address of physical 0. */
    uint64_t kernel_phys_base;             /**< Where the image was loaded; 0 if unknown. */
    uint64_t kernel_virt_base;             /**< Virtual address of that byte. */
    graphics::FramebufferInfo framebuffer; /**< Valid if has_framebuffer. */
    bool has_framebuffer;                  /**< A usable mode was found. */
    char bootloader_name[BOOT_STRING_CAPACITY];    /**< Copied: the original is reclaimable. */
    char bootloader_version[BOOT_STRING_CAPACITY]; /**< Copied likewise. */
    uint64_t rsdp_address;                 /**< As provided (HHDM virtual), 0 if absent. */
    int64_t boot_time;                     /**< Unix time at boot, from the firmware clock. */
    bool has_boot_time;                    /**< The loader supplied boot_time. */
    Firmware firmware;                     /**< Unknown if not reported. */
    arch::CpuInfo cpu;                     /**< From CPUID. */
};

/**
 * @brief Read the loader's responses and fill the memory map module.
 * @param out Receives the result.
 * @return false if the protocol revision, HHDM or memory map is missing.
 */
bool boot_read_info(BootInfo& out);

/**
 * @brief Forget every loader response pointer. Call before reclaiming loader
 * memory; boot_read_info() fails afterwards instead of reading freed frames.
 */
void boot_drop_loader_responses();

/** @brief @return The information captured by boot_read_info(). */
const BootInfo& boot_info();

} // namespace chicken::kernel

#endif /* CHICKEN_KERNEL_BOOT_INFO_H */
